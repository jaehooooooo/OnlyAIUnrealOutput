import glob, os, sys
from PIL import Image
d = sys.argv[1]
files = sorted(glob.glob(os.path.join(d, "shot_*.png")))
cols = 3; tw, th = 960, 540
for page in range(0, len(files), 6):
    chunk = files[page:page+6]
    sheet = Image.new("RGB", (tw*cols, th*((len(chunk)+cols-1)//cols)))
    for i, f in enumerate(chunk):
        im = Image.open(f).convert("RGB").resize((tw, th), Image.LANCZOS)
        sheet.paste(im, ((i%cols)*tw, (i//cols)*th))
    out = os.path.join(d, "sheet_%d.jpg" % (page//6))
    sheet.save(out, quality=88)
    print(out, [os.path.basename(f) for f in chunk])
