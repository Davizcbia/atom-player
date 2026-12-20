"""logo-ideas/{black,white}*.png, made by logo.py, into icon/{black,white}.ico."""
import os
from PIL import Image
R = os.path.dirname(os.path.abspath(__file__)) + '/../'
for name in ('black', 'white'):
    def at(s):
        im = Image.open(f'{R}logo-ideas/{name}{"" if s > 64 else "-mid" if s > 40 else "-small"}.png').crop((38, 38, 986, 986)) # no empty margin: as large as the other icons
        return im.convert('RGBa').resize((s, s), Image.LANCZOS).convert('RGBA')
    sizes = [256, 128, 96, 80, 72, 64, 60, 48, 40, 36, 32, 30, 24, 20, 16]
    all_ = [at(s) for s in sizes]
    all_[0].save(f'{R}icon/{name}.ico', sizes=[(s, s) for s in sizes], append_images=all_[1:])
    with Image.open(f'{R}icon/{name}.ico') as i: print(name, sorted(i.info['sizes']), os.path.getsize(f'{R}icon/{name}.ico'))
