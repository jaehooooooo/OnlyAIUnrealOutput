"""Step 1: cut the printed image out of the wall photo and straighten it.

Outputs (Tools/build):
  T_Painting.png   - rectified painting, 1280x1024, sRGB
  T_WallPhoto.png  - the wall photo, used only by the on-monitor preview
and a few gridded inspection sheets in Tools/build/debug.
"""
import os

import numpy as np
from PIL import Image, ImageDraw

from harmony_common import (BUILD, DEBUG, PHOTO_CORNERS, RECT_H, RECT_W,
                            SOURCE_PHOTO)


def homography(src, dst):
    """3x3 H with dst ~ H * src for four point pairs."""
    a = []
    for (x, y), (u, v) in zip(src, dst):
        a.append([x, y, 1, 0, 0, 0, -u * x, -u * y, -u])
        a.append([0, 0, 0, x, y, 1, -v * x, -v * y, -v])
    _, _, vt = np.linalg.svd(np.asarray(a, dtype=np.float64))
    h = vt[-1].reshape(3, 3)
    return h / h[2, 2]


def warp(photo, h_out_to_photo, size):
    """Sample `photo` (float array HxWx3) through a homography with bicubic-ish quality."""
    w, h = size
    # PIL wants the 8 coefficients mapping output pixel -> input pixel.
    m = h_out_to_photo / h_out_to_photo[2, 2]
    coeffs = (m[0, 0], m[0, 1], m[0, 2], m[1, 0], m[1, 1], m[1, 2], m[2, 0], m[2, 1])
    return photo.transform((w, h), Image.PERSPECTIVE, coeffs, Image.BICUBIC)


def main():
    photo = Image.open(SOURCE_PHOTO).convert("RGB")

    # Pixel centres: output pixel (i + 0.5) / W  <->  uv.
    dst = [(0, 0), (RECT_W, 0), (RECT_W, RECT_H), (0, RECT_H)]
    h = homography(dst, PHOTO_CORNERS)
    rect = warp(photo, h, (RECT_W, RECT_H))
    rect.save(os.path.join(BUILD, "T_Painting.png"))
    photo.save(os.path.join(BUILD, "T_WallPhoto.png"))

    # Inspection sheets: a UV grid every 0.05 so element positions can be read off.
    scale = 2
    big = rect.resize((RECT_W * scale, RECT_H * scale), Image.LANCZOS)
    d = ImageDraw.Draw(big)
    for i in range(1, 20):
        u = i / 20
        major = i % 2 == 0
        col = (255, 60, 60) if major else (255, 160, 60)
        x = u * RECT_W * scale
        y = u * RECT_H * scale
        d.line([(x, 0), (x, RECT_H * scale)], fill=col, width=1)
        d.line([(0, y), (RECT_W * scale, y)], fill=col, width=1)
        if major:
            for j in range(1, 10):
                d.text((x + 3, j / 10 * RECT_H * scale + 3), "%.1f,%.1f" % (u, j / 10), fill=(255, 255, 0))
    big.save(os.path.join(DEBUG, "grid_full.png"))
    half_w = RECT_W * scale // 2
    half_h = RECT_H * scale // 2
    names = {(0, 0): "tl", (1, 0): "tr", (0, 1): "bl", (1, 1): "br"}
    for (ix, iy), name in names.items():
        big.crop((ix * half_w, iy * half_h, (ix + 1) * half_w, (iy + 1) * half_h)).save(
            os.path.join(DEBUG, "grid_%s.png" % name))
    print("rectified ->", os.path.join(BUILD, "T_Painting.png"))


if __name__ == "__main__":
    main()
