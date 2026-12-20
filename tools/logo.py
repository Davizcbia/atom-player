"""The mark of Atom Player: the note of logo-ideas/source-dark.jpg in grains, black and white only. It is whole in the middle;
in two corners it runs out along the rim of the tile and comes apart. logo.py <out folder> [seed]"""
import os, sys, numpy as np
from PIL import Image, ImageDraw, ImageFont
S, B = 2048, 1888   # canvas, the tile in it

def enc(a): a = np.clip(a, 0, 1); return np.where(a <= 0.0031308, a * 12.92, 1.055 * a ** (1 / 2.4) - 0.055)
fx = np.fft.rfftfreq(S)[None, :]; fy = np.fft.fftfreq(S)[:, None]
def blur(a, s):
    if a.ndim == 3: return np.stack([blur(a[..., k], s) for k in range(3)], -1)
    return np.fft.irfft2(np.fft.rfft2(a) * np.exp(-2 * (np.pi * s) ** 2 * (fx ** 2 + fy ** 2)), (S, S))
yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
def take(a, x, y): return a[np.clip(y, 0, S - 1).astype(int), np.clip(x, 0, S - 1).astype(int)]

def bez(p, n=40):
    t = np.linspace(0, 1, n)[:, None]; p = [np.array(q, float) for q in p]
    return (1 - t) ** 3 * p[0] + 3 * (1 - t) ** 2 * t * p[1] + 3 * (1 - t) * t * t * p[2] + t ** 3 * p[3]
def tile(grow=0.0):
    """Apple's continuous corner: the curve starts early and has no seam with the straight side."""
    r = 0.2237 * B
    c = np.concatenate([bez([(1.52866, 0), (1.08849, 0), (0.86841, 0), (0.63149, 0.07491)]), bez([(0.63149, 0.07491), (0.37282, 0.16906), (0.16906, 0.37282), (0.07491, 0.63149)]),
                        bez([(0.07491, 0.63149), (0, 0.86841), (0, 1.08849), (0, 1.52866)])]) * r
    a = np.concatenate([c, (c * [1, -1] + [0, B])[::-1], c * [-1, -1] + [B, B], (c * [-1, 1] + [B, 0])[::-1]])
    a = (a - B / 2) * ((B + 2 * grow) / B) + S / 2
    im = Image.new('L', (S * 2, S * 2)); ImageDraw.Draw(im).polygon([tuple(q) for q in a * 2], fill=255)
    return np.asarray(im.resize((S, S), Image.BOX)) / 255.0

def splat(canvas, x, y, r, c, soft=0.40):
    for a, b in ((0, 1.3), (1.3, 1.9), (1.9, 2.8), (2.8, 4), (4, 6), (6, 9), (9, 14), (14, 22), (22, 40)):
        m = (r >= a) & (r < b)
        if not m.any(): continue
        X, Y, R, C = x[m], y[m], np.maximum(r[m], 0.75), c[m]
        k = int(np.ceil(b)) + 1; ix, iy = np.floor(X).astype(int), np.floor(Y).astype(int)
        for dy in range(-k, k + 1):
            for dx in range(-k, k + 1):
                d = np.hypot(ix + dx + .5 - X, iy + dy + .5 - Y)
                w = np.clip((R - d) / np.maximum(soft * R, 1.0) + 0.5, 0, 1)
                q = (w > 0) & (ix + dx >= 0) & (ix + dx < S) & (iy + dy >= 0) & (iy + dy < S)
                if q.any():
                    for ch in range(3): np.add.at(canvas[..., ch], (iy[q] + dy, ix[q] + dx), C[q, ch] * w[q])


def smooth(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

def mark(dark, big=1.0, seed=11):
    """big: how large the grains are; above 1.5 it is one of the small sizes, made to be read"""
    rng = np.random.default_rng(seed); tiny = big > 1.5
    def field(s): f = blur(rng.standard_normal((S, S)), s); return f / f.std()
    loose = 0.8 * field(120) + 0.5 * field(36); heap = 0.7 * field(40) + 0.5 * field(13)
    psi = field(170) * 120 + field(64) * 34 + field(24) * 7; gy, gx = np.gradient(psi); vx, vy = gy, -gx
    T = tile(); inner = blur(tile(-16), 7)
    im = Image.open(os.path.dirname(os.path.abspath(__file__)) + '/../logo-ideas/source-dark.jpg').convert('RGB').crop((3, 2, 821, 821)).resize((B, B), Image.BICUBIC)
    o = (S - B) // 2; L = np.zeros((S, S)); L[o:o + B, o:o + B] = np.asarray(im).astype(float) @ [0.34, 0.46, 0.20] / 255 # the colours as greys: white, then what it runs out into
    u, v = (xx - S / 2) / B, (yy - S / 2) / B
    L = blur(L, 2.5) * T * (1 - smooth(0.54, 0.62, np.abs(u + v))); m = smooth(0.66, 0.82, L) # the other two corners are only glass
    along = u * 0.80 - v * 0.60
    D = np.maximum(smooth(0.27, 0.50, along + 0.030 * loose), smooth(0.34, 0.53, -along + 0.030 * loose)) # how far it has come apart
    if big > 3: # 32 pixels and less: only the note, whole, with room around it (logo-ideas/note.png)
        L = np.zeros((S, S)); L[o:o + B, o:o + B] = np.asarray(Image.open(os.path.dirname(os.path.abspath(__file__)) + '/../logo-ideas/note.png').convert('L').resize((B, B), Image.LANCZOS)) / 255.0
        L = np.clip((blur(L, 16) - 0.36) * 8 + 0.5, 0, 1); m = L; D = D * 0
    elif tiny: L = L * (1 - 0.55 * D); m = m * (1 - 0.55 * D); D = D * 0.6
    h = np.sqrt(np.clip(blur(m, 26) * m, 0, 1)) * 60; ny, nx = np.gradient(blur(h, 14)); lit = np.clip(0.78 + 0.22 * (nx + ny), 0.5, 1.15)
    edge = np.clip(1.25 - 1.5 * blur(m, 14), 0, 1) * m
    light = np.zeros((S, S, 3))
    def lay(weight, n, size, tail, most, rough, far, bright, vary, power=1.5):
        p = np.cumsum(np.maximum(weight, 0).ravel())
        if p[-1] < 1: return
        if tiny and far[1]: n = n // 14 # they are that much larger
        i = np.minimum(np.searchsorted(p, rng.random(n) * p[-1]), S * S - 1)
        x, y = i % S + rng.random(n), i // S + rng.random(n); d, l = take(D, x, y), take(lit, x, y) * (0.30 + 0.70 * take(L, x, y))
        stray = (rough[0] + rough[1] * d) * np.minimum(1 / np.sqrt(rng.random(n) + 0.01), 8); x += rng.normal(0, 1, n) * stray; y += rng.normal(0, 1, n) * stray
        f = rng.random(n) ** power * (far[0] + far[1] * d); own = rng.normal(0, 0.35, (2, n)); turn = np.where(take(along, x, y) > 0, 1.0, -1.0) # back into the tile, away from the corner
        for _ in range(24):
            x = x + f / 24 * (own[0] + 1.0 * take(vx, x, y) - 0.30 * turn + rng.normal(0, 0.7, n)); y = y + f / 24 * (own[1] + 1.0 * take(vy, x, y) + 0.30 * turn + rng.normal(0, 0.7, n))
        gone = np.clip(f / 260, 0, 1); r = np.minimum(size * big * (0.55 + 0.6 * rng.pareto(tail, n)), most * big) * (1 - 0.35 * gone); w = take(inner, x, y)
        splat(light, x, y, r, (bright * l * ((1 - vary) + vary * (0.1 + 2.7 * rng.random(n) ** 2)) * (1 - 0.45 * gone) * w)[:, None] * np.ones(3))
    whole = m * (1 - D) ** 1.5
    crowd = np.exp(0.35 * heap)
    light += (whole * lit * (1.6 if tiny else 0.62 if dark else 1.30))[..., None]                                # it is solid; the grains lie on it
    lay(whole * crowd + 0.25 * whole * edge, 150000, 1.5, 3.2, 6, (0.5, 3), (0, 0), 0.60, 1.0)
    lay(whole * crowd, 7000, 2.8, 2.8, 9, (0.5, 3), (0, 0), 0.6, 0.8)
    lay(L * smooth(0.02, 0.5, D) * np.exp(0.25 * heap), 210000, 1.25, 2.9, 7, (0.8, 3.5), (0, 60), 0.60 if dark else 0.80, 0.9, 2.5) # what runs out along the rim
    lay(L * D ** 1.5, 34000, 1.3, 2.6, 9, (3, 12), (0, 420), 0.75, 0.9, 1.6)                     # and what leaves it
    lay(L * D ** 2, 260, 4.0, 2.4, 14, (6, 14), (0, 460), 0.6, 0.5, 1.0)
    lay(np.clip(L - 0.10, 0, 1) * (1 - m) * (1 - D) * (blur(m, 30) > 0.02), 16000, 1.3, 3.0, 5, (1.5, 0), (10, 0), 0.5, 0.9) # the blur beside the stem
    lay(edge * (1 - D), 9000, 1.2, 3.0, 4, (3.5, 0), (14, 0), 0.5, 0.9, 2.5)                   # a little dust everywhere at its edge
    def strew(weight, n, size, tail, power, most):
        p = np.cumsum(weight.ravel()); i = np.minimum(np.searchsorted(p, rng.random(n) * p[-1]), S * S - 1); to = np.zeros((S, S, 3))
        splat(to, i % S + rng.random(n), i // S + rng.random(n), np.minimum(size * (0.55 + 0.6 * rng.pareto(tail, n)), most), (0.06 + 1.5 * rng.random(n) ** power)[:, None] * np.ones(3), 0.30); return to[..., 0]
    sand, glass = None, 0
    if not tiny: # ground, edge of the tile and the light on its glass rim are grains too
        sand = strew(T * np.exp(0.10 * loose), 330000, 1.75, 4.5, 3.4, 5.0) + 0.7 * strew(T, 9000, 3.0, 4.5, 2.5, 7.0)
        T = np.clip(np.maximum(tile(-5), strew(np.clip(tile(0) - tile(-10), 0, 1), 26000, 2.6, 5.0, 0.3, 4.5) * 1.6), 0, 1)
        q = (u + v) * 1.0; shine = 0.20 + 1.0 * np.clip(np.abs(q) * 2.0 - 0.75, 0, 1) + 0.35 * smooth(0.2, 0.5, np.abs(u)) * (np.abs(v) < 0.36) # upper left and lower right, and the sides
        rim = (np.clip(tile(-7) - tile(-15), 0, 1) * 0.8 + np.clip(tile(-96) - tile(-101), 0, 1) * 1.0 + 0.025 * np.clip(tile(-15) - tile(-96), 0, 1)) * shine * (1 - m)
        glass = strew(np.clip(rim * np.exp(0.35 * loose), 0, None), 30000, 1.25, 3.4, 1.5, 4.0)[..., None] * (0.35 + 0.65 * np.clip(shine, 0, 1))[..., None]
    down = np.clip((yy - 80) / B, 0, 1)[..., None]
    if dark:
        all_ = light + glass * 0.20
        all_ = all_ + blur(all_, 9) * 0.10 + blur(all_, 36) * 0.05 + blur(all_, 110) * 0.030
        near = blur(np.maximum(light, 0), 75) * 0.45 + blur(np.maximum(light, 0), 200) * 0.30
        base = (0.0110 - 0.0070 * down) * np.ones(3)
        if sand is not None: base = base * 0.35 + np.minimum(sand, 2.2)[..., None] * (0.0165 - 0.0085 * down + 0.10 * near)
        rgb = base + 0.93 * (1 - np.exp(-1.9 * np.maximum(all_, 0))) * (1 - base)
    else:
        rgb = np.exp(-3.3 * np.maximum(light, 0)) * (0.985 - 0.060 * down) * (1 - blur(m, 34)[..., None] * (1 - m[..., None]) * 0.10)
        if sand is not None: rgb = rgb * (1 - np.minimum(sand, 2.2)[..., None] * (0.060 + 0.030 * down + 0.08 * blur(m, 70)[..., None])) * (1 - 0.20 * np.minimum(glass, 2.0))
    a = T[..., None]
    p = np.concatenate([np.clip(rgb, 0, 1) * a, a * np.ones(1)], -1).reshape(S // 2, 2, S // 2, 2, 4).mean((1, 3))
    return Image.fromarray((np.clip(np.concatenate([enc(p[..., :3] / np.maximum(p[..., 3:], 1e-4)), p[..., 3:]], -1), 0, 1) * 255 + 0.5).astype(np.uint8), 'RGBA')

if __name__ == '__main__':
    OUT = sys.argv[1]; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 11
    os.makedirs(OUT, exist_ok=True)
    W = Image.new('RGB', (2080, 1230)); d = ImageDraw.Draw(W)
    for x in (0, 1040): d.rectangle((x, 0, x + 1040, 1230), fill=(58, 92, 138) if x == 0 else (150, 176, 204)) # a colour, to see what is clear
    for col, dark in enumerate((True, False)):
        name = 'black' if dark else 'white'; im, mid, tiny = mark(dark, 1.0, seed), mark(dark, 2.2, seed), mark(dark, 3.2, seed)
        im.save(f'{OUT}/{name}.png'); mid.save(f'{OUT}/{name}-mid.png'); tiny.save(f'{OUT}/{name}-small.png')
        W.paste(im, (1040 * col + 8, 8), im); x = 1040 * col + 180
        for s in (128, 64, 48, 32, 24, 16):
            t = (im if s > 64 else mid if s > 32 else tiny).resize((s, s), Image.LANCZOS); W.paste(t, (x, 1064 + (128 - s) // 2), t); x += s + 60
    W.save(OUT + '/logos.jpg', quality=93)
