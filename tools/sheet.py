# Puts pictures side by side: sheet.py out.jpg columns width files...
import sys
from PIL import Image
out, cols, w = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
ims = [Image.open(f).convert('RGB') for f in sys.argv[4:]]
h = w * 9 // 16
s = Image.new('RGB', (w * cols, h * ((len(ims) + cols - 1) // cols)))
for i, im in enumerate(ims):
    im.thumbnail((w, h)); s.paste(im, (i % cols * w, i // cols * h))
s.save(out, quality=90)
