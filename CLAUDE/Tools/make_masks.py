"""Step 2: derive the light masks of the show from the rectified painting.

Outputs (Tools/build), all 1280x1024 unless noted:
  T_MaskA.png  R = gold things (fruit, seed pods, berries)   G = whites (blossoms, rims, plate)
               B = darkness (1 = black paint)                 A = edges / cracks
  T_MaskB.png  R = cello silhouette (body + neck)            G = vessels (vase, cup, bowl, plate)
               B = the pale figure in the middle              A = blossoms (flowers + lotus pod)
  T_Glow.png   256x256 colour field of the painting bleeding onto the wall,
               covering plane coordinates uv in [-1, 2] x [-1, 2].
"""
import os

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as ndi

from harmony_common import BUILD, DEBUG, RECT_H, RECT_W

W, H = RECT_W, RECT_H


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def to_img(arr):
    return Image.fromarray(np.clip(arr * 255.0 + 0.5, 0, 255).astype(np.uint8))


def poly_mask(points, blur=0.0):
    img = Image.new("L", (W * 2, H * 2), 0)
    ImageDraw.Draw(img).polygon([(u * W * 2, v * H * 2) for u, v in points], fill=255)
    m = np.asarray(img.resize((W, H), Image.LANCZOS)).astype(np.float32) / 255.0
    return ndi.gaussian_filter(m, blur) if blur > 0 else m


def ellipse_mask(cu, cv, ru, rv, blur=0.0):
    yy, xx = np.mgrid[0:H, 0:W]
    u = (xx + 0.5) / W
    v = (yy + 0.5) / H
    d = ((u - cu) / ru) ** 2 + ((v - cv) / rv) ** 2
    m = (d <= 1.0).astype(np.float32)
    return ndi.gaussian_filter(m, blur) if blur > 0 else m


def box_window(u0, v0, u1, v1, soft=0.01):
    yy, xx = np.mgrid[0:H, 0:W]
    u = (xx + 0.5) / W
    v = (yy + 0.5) / H
    return (smoothstep(u0 - soft, u0 + soft, u) * (1 - smoothstep(u1 - soft, u1 + soft, u)) *
            smoothstep(v0 - soft, v0 + soft, v) * (1 - smoothstep(v1 - soft, v1 + soft, v)))


def chaikin(points, rounds=2):
    """Corner-cutting subdivision: turns a rough hand-traced polygon into a smooth outline."""
    pts = list(points)
    for _ in range(rounds):
        out = []
        n = len(pts)
        for i in range(n):
            (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
            out.append((0.75 * x0 + 0.25 * x1, 0.75 * y0 + 0.25 * y1))
            out.append((0.25 * x0 + 0.75 * x1, 0.25 * y0 + 0.75 * y1))
        pts = out
    return pts


def snap_to_dark(poly, darkish, grow=6):
    """Let a traced outline breathe by `grow` pixels, but only over dark paint."""
    st = np.ones((3, 3))
    outer = ndi.binary_dilation(poly, structure=st, iterations=grow)
    inner = ndi.binary_erosion(poly, structure=st, iterations=grow)
    m = inner | (outer & darkish)
    m = ndi.binary_closing(m, structure=st, iterations=3)
    m = ndi.binary_opening(m, structure=st, iterations=2)
    return ndi.binary_fill_holes(m)


def main():
    rgb = np.asarray(Image.open(os.path.join(BUILD, "T_Painting.png")).convert("RGB")).astype(np.float32) / 255.0
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    lum = 0.299 * r + 0.587 * g + 0.114 * b
    mx = rgb.max(-1)
    mn = rgb.min(-1)
    sat = (mx - mn) / (mx + 1e-4)
    # hue in degrees
    hue = np.zeros_like(lum)
    d = mx - mn + 1e-6
    is_r = (mx == r)
    is_g = (mx == g) & ~is_r
    is_b = ~is_r & ~is_g
    hue[is_r] = (60 * ((g - b) / d) % 360)[is_r]
    hue[is_g] = (60 * ((b - r) / d) + 120)[is_g]
    hue[is_b] = (60 * ((r - g) / d) + 240)[is_b]

    yy, xx = np.mgrid[0:H, 0:W]
    U = (xx + 0.5) / W
    V = (yy + 0.5) / H

    # ---- gold ---------------------------------------------------------
    warm = smoothstep(4, 14, hue) * (1 - smoothstep(72, 92, hue))
    gold = warm * smoothstep(0.20, 0.38, sat) * smoothstep(0.10, 0.22, mx)
    gold = ndi.gaussian_filter(ndi.grey_closing(gold, size=(11, 11)), 1.8)
    # the warm strings on the neck are not "gold things"
    neck_band = np.abs(U - (0.1483 + 0.0522 * V)) < 0.022
    gold = np.where(neck_band & (V < 0.80), gold * 0.0, gold)
    gold = np.clip(gold * 1.15, 0, 1)

    # ---- white --------------------------------------------------------
    white = smoothstep(0.73, 0.86, mn) * (1 - smoothstep(0.10, 0.22, sat))
    white = ndi.gaussian_filter(white, 0.8)

    # ---- dark ---------------------------------------------------------
    dark = 1.0 - smoothstep(0.08, 0.34, lum)
    dark = ndi.gaussian_filter(dark, 0.8)

    # ---- edges --------------------------------------------------------
    sm = ndi.gaussian_filter(lum, 1.0)
    gx = ndi.sobel(sm, axis=1)
    gy = ndi.sobel(sm, axis=0)
    edge = np.hypot(gx, gy)
    edge = np.clip(edge / np.percentile(edge, 97.5), 0, 1) ** 0.8
    edge = ndi.gaussian_filter(edge, 0.7)

    # ---- cello --------------------------------------------------------
    # A hand-traced outline, then snapped to the dark paint so the edge follows the print.
    body_poly = poly_mask(chaikin([
        (0.127, 0.405), (0.100, 0.425), (0.082, 0.460), (0.075, 0.505), (0.076, 0.550),
        (0.090, 0.585), (0.104, 0.615), (0.106, 0.650), (0.088, 0.690), (0.084, 0.740),
        (0.085, 0.800), (0.094, 0.852), (0.117, 0.890), (0.156, 0.910), (0.234, 0.907),
        (0.273, 0.888), (0.297, 0.842), (0.303, 0.793), (0.297, 0.734), (0.281, 0.665),
        (0.252, 0.646), (0.251, 0.570), (0.272, 0.535), (0.268, 0.490), (0.256, 0.452),
        (0.234, 0.420), (0.190, 0.404)])) > 0.5
    body = snap_to_dark(body_poly, mx < 0.40, grow=7)
    neck = (np.abs(U - (0.1483 + 0.0522 * V)) < 0.0205) & (V < 0.45)
    cello = ndi.gaussian_filter((body | neck).astype(np.float32), 1.6)

    # ---- vessels ------------------------------------------------------
    vase_poly = poly_mask(chaikin([
        (0.863, 0.600), (0.893, 0.600), (0.897, 0.640), (0.908, 0.672), (0.912, 0.720),
        (0.926, 0.790), (0.934, 0.866), (0.930, 0.925), (0.914, 0.962), (0.842, 0.964),
        (0.824, 0.930), (0.812, 0.866), (0.810, 0.793), (0.818, 0.720), (0.826, 0.668),
        (0.858, 0.640)])) > 0.5
    vase = snap_to_dark(vase_poly, mx < 0.30, grow=6)
    cup = poly_mask([(0.538, 0.713), (0.646, 0.713), (0.640, 0.805), (0.548, 0.805)]) + ellipse_mask(0.592, 0.714, 0.054, 0.014)
    bowl = poly_mask([(0.343, 0.760), (0.458, 0.760), (0.436, 0.845), (0.366, 0.845)]) + ellipse_mask(0.400, 0.761, 0.058, 0.013)
    plate = ellipse_mask(0.674, 0.866, 0.078, 0.044) + ellipse_mask(0.674, 0.895, 0.060, 0.035)
    vessels = np.clip(vase.astype(np.float32) + cup + bowl + plate, 0, 1)
    vessels = ndi.gaussian_filter(vessels, 1.6)

    # ---- the pale figure ----------------------------------------------
    figure = poly_mask([
        (0.593, 0.402), (0.612, 0.402), (0.619, 0.470), (0.626, 0.500), (0.652, 0.515),
        (0.674, 0.560), (0.698, 0.655), (0.700, 0.690), (0.553, 0.690), (0.558, 0.655),
        (0.578, 0.560), (0.586, 0.512), (0.586, 0.470)], blur=3.0)

    # ---- blossoms -----------------------------------------------------
    flower_zone = np.clip(
        box_window(0.822, 0.405, 0.950, 0.565, 0.010) +
        ellipse_mask(0.778, 0.393, 0.022, 0.026, blur=2.0) +
        ellipse_mask(0.765, 0.426, 0.032, 0.034, blur=2.0), 0, 1)
    lotus_zone = ellipse_mask(0.658, 0.236, 0.050, 0.052, blur=3.0)
    petal = smoothstep(0.66, 0.84, mn) * (1 - smoothstep(0.12, 0.26, sat))
    pod = smoothstep(0.76, 0.88, mn) * (1 - smoothstep(0.10, 0.22, sat))
    blossoms = np.clip(ndi.gaussian_filter(ndi.grey_dilation(petal * flower_zone + pod * lotus_zone, size=(3, 3)), 0.8) * 1.2, 0, 1)

    mask_a = np.stack([gold, white, dark, edge], -1)
    mask_b = np.stack([cello, vessels, figure, blossoms], -1)
    to_img(mask_a).save(os.path.join(BUILD, "T_MaskA.png"))
    to_img(mask_b).save(os.path.join(BUILD, "T_MaskB.png"))

    # ---- wall glow field ----------------------------------------------
    # The painting's own colours, smeared far beyond its frame, as if the picture were a
    # window spilling its blue room onto the wall. Covers uv in [-1, 2]^2.
    lin = np.power(rgb, 2.2)
    small = np.asarray(Image.fromarray((lin * 255).astype(np.uint8)).resize((160, 128), Image.BOX)).astype(np.float32) / 255.0
    field = np.zeros((384, 480, 3), np.float32)       # 3x the painting in each axis
    weight = np.zeros((384, 480), np.float32)
    field[128:256, 160:320] = small
    weight[128:256, 160:320] = 1.0
    acc = np.zeros_like(field)
    wacc = np.zeros_like(weight)
    for sigma, gain in ((6, 1.0), (16, 0.9), (40, 0.8), (90, 0.7)):
        acc += gain * ndi.gaussian_filter(field, (sigma, sigma, 0), mode="constant")
        wacc += gain * ndi.gaussian_filter(weight, sigma, mode="constant")
    colour = acc / np.maximum(wacc[..., None], 1e-4)
    reach = np.clip(wacc / wacc.max(), 0, 1)
    glow = np.concatenate([np.power(np.clip(colour, 0, 1), 1 / 2.2), reach[..., None]], -1)
    to_img(glow).resize((256, 256), Image.LANCZOS).save(os.path.join(BUILD, "T_Glow.png"))

    # ---- inspection sheet ---------------------------------------------
    def tint(m, col):
        return m[..., None] * np.asarray(col, np.float32)

    sheet_a = np.clip(rgb * 0.25 + tint(gold, (1, 0.7, 0.1)) + tint(white, (0.6, 0.9, 1.0)) * 0.9, 0, 1)
    sheet_b = np.clip(rgb * 0.25 + tint(cello, (1, 0.35, 0.1)) * 0.8 + tint(vessels, (0.2, 1, 0.4)) * 0.7 +
                      tint(figure, (0.9, 0.3, 1)) * 0.7 + tint(blossoms, (1, 1, 1)), 0, 1)
    sheet_c = np.clip(np.stack([edge, dark, dark * 0], -1), 0, 1)
    to_img(sheet_a).save(os.path.join(DEBUG, "mask_gold_white.png"))
    to_img(sheet_b).save(os.path.join(DEBUG, "mask_objects.png"))
    to_img(sheet_c).save(os.path.join(DEBUG, "mask_edge_dark.png"))
    to_img(glow[..., :3] * glow[..., 3:4]).save(os.path.join(DEBUG, "glow.png"))
    print("masks written")


if __name__ == "__main__":
    main()
