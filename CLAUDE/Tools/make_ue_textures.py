"""Prepares the textures Unreal imports.

The picture textures are resampled to 1024 x 1024 (power of two, so they get a full mip
chain - the shader picks the mip that matches the projector's pixel size on the wall).
They are addressed in normalised painting coordinates, so the stretch does not matter.
"""
import os
import shutil

from PIL import Image

from harmony_common import BUILD

OUT = os.path.join(BUILD, "ue")
os.makedirs(OUT, exist_ok=True)

for name in ("T_Painting", "T_MaskA", "T_MaskB", "T_Field"):
    img = Image.open(os.path.join(BUILD, name + ".png"))
    # Channel by channel: Pillow resizes RGBA through premultiplied alpha, which would wipe
    # the mask channels wherever the alpha channel (an unrelated mask) is zero.
    img = Image.merge(img.mode, [band.resize((1024, 1024), Image.LANCZOS) for band in img.split()])
    img.save(os.path.join(OUT, name + ".png"))
    print(name, img.mode, img.size)

for name in ("T_Glow", "T_WallPhoto"):
    shutil.copyfile(os.path.join(BUILD, name + ".png"), os.path.join(OUT, name + ".png"))
    print(name, "copied")
