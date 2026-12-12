"""Step 2b: geometry fields of the painting, for line drawing and relighting.

Output (Tools/build), 1280x1024:
  T_Field.png  R = signed distance to the nearest object outline (cello, bowl, cup, plate,
                   vase, figure). 0.5 = on the outline, +-0.5 = +-FIELD_RANGE painting heights,
                   positive outside. Lets the shader draw an outline of any width, crisp at
                   any projector resolution, and grow it from nothing.
               G = how far round its object a point lies (0..1, starting under the object
                   and running clockwise), so an outline can be drawn progressively.
               B = relief: 0.5 = flat. Fine plaster grain and paint edges, with the objects
                   standing slightly proud of the wall, for a light that rakes across them.
               A = which object is nearest: (index + 1) / 6 in the order above.

  ue/T_DistA.png, ue/T_DistB.png  (2048x2048, 16 bits per channel; they cover the picture
               plus DIST_PAD_X / DIST_PAD_Y painting heights of wall on every side, so the
               waves keep their true shape after they leave the frame)
               One long-range signed distance field per thing in the picture, so that a wave
               can leave each of them in its own shape and keep that shape as it crosses the
               picture and the wall:
                 A = cello, bowl, cup, plate      B = vase, figure, flowers, all of them
               value = (distance + DIST_BIAS) / DIST_SPAN, distance in painting heights,
               negative inside the thing. 16 bits because a wave front is only a few
               thousandths of the picture wide; 8 bits would terrace it.

Reads T_Painting.png and T_MaskB.png, so run make_masks.py first.
"""
import struct
import zlib
import os

import numpy as np
from PIL import Image
from scipy import ndimage as ndi

from harmony_common import BUILD, DEBUG, RECT_H, RECT_W

FIELD_RANGE = 0.04  # painting heights mapped to half the 8-bit range
DIST_BIAS = 0.25    # the shader decodes distance = value * DIST_SPAN - DIST_BIAS
DIST_SPAN = 2.25
DIST_PAD_X = 1.0    # painting heights of wall included left and right of the picture
DIST_PAD_Y = 0.75   # and above and below


def write_png16(path, arr):
    """RGBA, 16 bits per channel (Pillow cannot write this)."""
    h, w, c = arr.shape
    assert c == 4
    raw = np.ascontiguousarray(arr.astype(">u2")).tobytes()
    stride = w * c * 2
    rows = b"".join(b"\x00" + raw[i * stride:(i + 1) * stride] for i in range(h))

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 16, 6, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(rows, 6)) + chunk(b"IEND", b""))


def signed_distance(mask, height):
    """Distance to the outline of mask in painting heights, negative inside, lightly smoothed."""
    outside = ndi.distance_transform_edt(~mask).astype(np.float32)
    inside = ndi.distance_transform_edt(mask).astype(np.float32)
    d = np.where(mask, 0.5 - inside, outside - 0.5)
    return ndi.gaussian_filter(d, 1.3) / height


def to_img(arr):
    return Image.fromarray(np.clip(arr * 255.0 + 0.5, 0, 255).astype(np.uint8))


def main():
    rgb = np.asarray(Image.open(os.path.join(BUILD, "T_Painting.png")).convert("RGB")).astype(np.float32) / 255.0
    lum = rgb @ np.array([0.299, 0.587, 0.114], np.float32)
    mb = np.asarray(Image.open(os.path.join(BUILD, "T_MaskB.png"))).astype(np.float32) / 255.0
    H, W = lum.shape
    assert (W, H) == (RECT_W, RECT_H)

    cello = mb[..., 0] > 0.5
    figure = mb[..., 2] > 0.5
    labels, count = ndi.label(mb[..., 1] > 0.5)
    parts = [labels == i for i in range(1, count + 1)]
    parts = [p for p in parts if p.sum() > 1500]
    parts.sort(key=lambda p: ndi.center_of_mass(p)[1])  # left to right: bowl, cup, plate, vase
    assert len(parts) == 4, "expected bowl, cup, plate and vase, found %d vessels" % len(parts)
    # Round off the pixel-level wiggles of the traced masks: an outline drawn in light shows them.
    objects = [ndi.gaussian_filter(o.astype(np.float32), 2.6) > 0.5 for o in [cello] + parts + [figure]]
    names = ["cello", "bowl", "cup", "plate", "vase", "figure"]

    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    best = np.full((H, W), 1e9, np.float32)
    signed = np.full((H, W), 1e9, np.float32)
    angle = np.zeros((H, W), np.float32)
    ident = np.zeros((H, W), np.float32)
    for i, obj in enumerate(objects):
        outside = ndi.distance_transform_edt(~obj).astype(np.float32)
        inside = ndi.distance_transform_edt(obj).astype(np.float32)
        d = np.where(obj, 0.5 - inside, outside - 0.5)  # pixels, negative inside
        cy, cx = ndi.center_of_mass(obj)
        a = np.arctan2(-(xx - cx), (yy - cy)) / (2 * np.pi)  # 0 straight below, clockwise on screen
        a = a - np.floor(a)
        near = np.abs(d) < best
        best = np.where(near, np.abs(d), best)
        signed = np.where(near, d, signed)
        angle = np.where(near, a, angle)
        ident = np.where(near, (i + 1) / 6.0, ident)
        print("%-7s centre (%.3f, %.3f)  area %.3f" % (names[i], cx / W, cy / H, obj.mean()))

    sdf = np.clip(0.5 + (signed / H) / (2 * FIELD_RANGE), 0, 1)

    fine = ndi.gaussian_filter(lum, 1.2) - ndi.gaussian_filter(lum, 9.0)
    union = np.clip(sum(o.astype(np.float32) for o in objects), 0, 1)
    proud = ndi.gaussian_filter(union, 3.5)
    relief = np.clip(0.5 + 1.5 * fine + 0.30 * (proud - 0.5) * (proud > 0.02), 0, 1)

    field = np.stack([sdf, angle, relief, ident], -1)
    to_img(field).save(os.path.join(BUILD, "T_Field.png"))

    line = np.exp(-((signed / 1.6) ** 2))
    sheet = np.clip(rgb * 0.25 + line[..., None] * np.array([0.6, 0.9, 1.0]) * (0.3 + 0.7 * angle[..., None]), 0, 1)
    to_img(sheet).save(os.path.join(DEBUG, "field_outline.png"))
    to_img(np.stack([relief] * 3, -1)).save(os.path.join(DEBUG, "field_relief.png"))
    print("T_Field.png written")

    # ---- long-range distance fields, one per thing --------------------------------------
    flowers = ndi.gaussian_filter((mb[..., 3] > 0.5).astype(np.float32), 2.2) > 0.35
    flowers = ndi.binary_opening(flowers, iterations=1)
    things = objects[:5] + [objects[5], flowers]
    px, py = int(round(DIST_PAD_X * H)), int(round(DIST_PAD_Y * H))
    things = [np.pad(t, ((py, py), (px, px))) for t in things]
    dists = [signed_distance(t, H) for t in things]
    dists.append(np.minimum.reduce(dists))
    tnames = names[:5] + ["figure", "flowers", "all"]
    out_dir = os.path.join(BUILD, "ue")
    os.makedirs(out_dir, exist_ok=True)
    for label, group in (("A", dists[:4]), ("B", dists[4:])):
        stack = np.stack([ndi.zoom(d, (2048.0 / d.shape[0], 2048.0 / d.shape[1]), order=1) for d in group], -1)
        enc = np.clip((stack + DIST_BIAS) / DIST_SPAN, 0.0, 1.0)
        assert enc.min() > 0.001, "zero would be read as empty alpha by some importers"
        write_png16(os.path.join(out_dir, "T_Dist%s.png" % label), np.round(enc * 65535.0).astype(np.uint16))
    for n, d in zip(tnames, dists):
        print("%-7s distance %.3f .. %.3f" % (n, d.min(), d.max()))

    # what a wave leaving each thing looks like: contour lines every 0.05 painting heights
    cols = [(0.6, 0.8, 1.0), (1.0, 0.9, 0.6), (0.7, 1.0, 0.8), (1.0, 0.7, 0.7), (0.8, 0.7, 1.0), (0.9, 0.9, 0.9), (1.0, 1.0, 1.0)]
    sheet = np.pad(rgb * 0.22, ((py, py), (px, px), (0, 0)))
    for d, c in zip(dists[:7], cols):
        ph = np.abs(((d / 0.05) + 0.5) % 1.0 - 0.5) * 0.05
        line = np.exp(-((ph * H / 1.2) ** 2)) * (d > 0) * np.exp(-d / 0.25)
        sheet = sheet + line[..., None] * np.array(c, np.float32) * 0.5
    to_img(np.clip(sheet, 0, 1)).save(os.path.join(DEBUG, "field_waves.png"))
    print("T_DistA.png, T_DistB.png written")

    # ---- data the C++ simulations and the other versions of the show need -----------------
    # A grid over the picture only, 200 cells per painting height (the wave tank's own grid).
    GW, GH = 250, 200
    core = [t[py:py + H, px:px + W] for t in things]                      # masks, picture only
    solid_d = [d[py:py + H, px:px + W] for d in dists[:6]]                # cello .. figure
    zoom = (GH / float(H), GW / float(W))
    bits = np.zeros((GH, GW), np.uint8)
    for i, m in enumerate(core):
        bits |= ((ndi.zoom(m.astype(np.float32), zoom, order=1) > 0.5).astype(np.uint8) << i)
    stack = np.stack([ndi.zoom(d, zoom, order=1) for d in solid_d], 0)
    nearest = stack.argmin(0).astype(np.uint8)
    sd = np.clip(np.round(stack.min(0) / 0.002), -127, 127).astype(np.int8)

    def c_array(ctype, name, arr):
        flat = arr.reshape(-1)
        rows = [", ".join(str(int(v)) for v in flat[i:i + 40]) for i in range(0, flat.size, 40)]
        return "const %s %s[%d] = {\n\t%s\n};\n" % (ctype, name, flat.size, ",\n\t".join(rows))

    src = os.path.join(os.path.dirname(BUILD), "..", "Source", "Harmony")
    with open(os.path.join(src, "HarmonyFieldData.cpp"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// Generated by Tools/make_fields.py - do not edit by hand.\n")
        f.write("#include \"HarmonyFieldData.h\"\n\n")
        f.write(c_array("uint8", "GHarmonyThingBits", bits))
        f.write(c_array("uint8", "GHarmonySolidNearest", nearest))
        f.write(c_array("int8", "GHarmonySolidDistance", sd))
    boxes = []
    for m in core:
        ys, xs = np.nonzero(m)
        boxes.append((xs.min() / W, ys.min() / H, (xs.max() + 1) / W, (ys.max() + 1) / H))
    with open(os.path.join(src, "HarmonyFieldData.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// Generated by Tools/make_fields.py - do not edit by hand.\n#pragma once\n#include \"CoreMinimal.h\"\n\n")
        f.write("// A grid over the printed image: %d x %d cells, 200 per painting height.\n" % (GW, GH))
        f.write("constexpr int32 GHarmonyGridW = %d;\nconstexpr int32 GHarmonyGridH = %d;\n" % (GW, GH))
        f.write("// bit i set = inside thing i (cello, bowl, cup, plate, vase, figure, flowers)\n")
        f.write("extern const uint8 GHarmonyThingBits[%d];\n" % (GW * GH))
        f.write("// which of cello, bowl, cup, plate, vase, figure is nearest\n")
        f.write("extern const uint8 GHarmonySolidNearest[%d];\n" % (GW * GH))
        f.write("// signed distance to the nearest of those, in units of 0.002 painting heights (negative inside)\n")
        f.write("extern const int8 GHarmonySolidDistance[%d];\n" % (GW * GH))
        f.write("// bounding boxes in painting coordinates (x0, y0, x1, y1)\n")
        f.write("static const float GHarmonyThingBox[7][4] = {\n%s\n};\n" % ",\n".join(
            "\t{ %.4ff, %.4ff, %.4ff, %.4ff }" % b for b in boxes))
    shaders = os.path.join(os.path.dirname(BUILD), "..", "Shaders")
    with open(os.path.join(shaders, "HarmonyGeom.ush"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// Generated by Tools/make_fields.py - do not edit by hand.\n")
        f.write("// Bounding boxes of the things in the picture, painting coordinates (x0, y0, x1, y1):\n")
        f.write("// cello, bowl, cup, plate, vase, figure, flowers\n")
        f.write("static const float4 HM_BOX[7] = {\n%s\n};\n" % ",\n".join("\tfloat4(%.4f, %.4f, %.4f, %.4f)" % b for b in boxes))
    for n, b in zip(tnames, boxes):
        print("%-7s box (%.3f, %.3f) - (%.3f, %.3f)" % ((n,) + b))
    print("HarmonyFieldData.cpp/.h, HarmonyGeom.ush written")


if __name__ == "__main__":
    main()
