"""Shared constants for the Harmony asset tools."""
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS = os.path.join(ROOT, "Tools")
SOURCE_PHOTO = os.path.join(TOOLS, "source", "wall_photo.webp")
BUILD = os.path.join(TOOLS, "build")          # intermediate files that get imported into Unreal
DEBUG = os.path.join(TOOLS, "build", "debug")  # inspection images, never imported
SHADERS = os.path.join(ROOT, "Shaders")

# Corners of the printed image inside the wall photo (pixels): TL, TR, BR, BL.
PHOTO_SIZE = (2000, 1500)
PHOTO_CORNERS = [
    (633.00, 456.37),
    (1372.29, 459.30),
    (1375.81, 1049.41),
    (631.55, 1048.75),
]

# Rectified painting texture. The printed image is 5:4.
RECT_W, RECT_H = 1280, 1024
ASPECT = RECT_W / RECT_H

for d in (BUILD, DEBUG, SHADERS):
    os.makedirs(d, exist_ok=True)
