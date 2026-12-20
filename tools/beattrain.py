# Teaches the small network of src/Beats.cpp with the songs of tools/beattrain.cpp; writes src/BeatsNet.h. Only numpy is needed.
# python beattrain.py <songs file> <songs for learning> <out.h> [steps]
import sys, time
import numpy as np
B, F = 11, 24 * 200
NEAR, FROM, TO = 7, (-9, -13, -20, -40), (-7, -10, -14, -21)
path, learn, out = sys.argv[1], int(sys.argv[2]), sys.argv[3]
steps = int(sys.argv[4]) if len(sys.argv) > 4 else 12000
raw = np.memmap(path, np.uint8, 'r')
one = F * B * 4 + F * 2
songs = len(raw) // one
X = np.empty((songs, F, B), np.float32); Y = np.empty((songs, F, 2), np.uint8)
for n in range(songs):
    r = raw[n * one:(n + 1) * one]
    X[n] = np.frombuffer(r[:F * B * 4].tobytes(), np.float32).reshape(F, B); Y[n] = r[F * B * 4:].reshape(F, 2)
C = np.concatenate([np.zeros((songs, 1, B), np.float64), np.cumsum(X, 1, dtype=np.float64)], 1)
print(songs, 'songs', flush=True)

def look(s, t, ahead):
    near = X[s[:, None], t[:, None] + np.arange(1 - NEAR, ahead + 1)].reshape(len(s), -1)
    far = [((C[s, t + b + 1] - C[s, t + a]) / (b - a + 1)).astype(np.float32) for a, b in zip(FROM, TO)]
    return np.concatenate([near] + far, 1)

def teach(ahead, sizes, seed):
    rng = np.random.default_rng(seed)
    dims = [(NEAR + ahead + 4) * B] + sizes + [2]
    W = [rng.normal(0, np.sqrt(2 / a), (a, b)).astype(np.float32) for a, b in zip(dims, dims[1:])]
    b = [np.zeros(d, np.float32) for d in dims[1:]]
    b[-1][:] = -2
    P = W + b; M = [np.zeros_like(p) for p in P]; V = [np.zeros_like(p) for p in P]
    def forward(x):
        acts = [x]
        for k in range(len(W)):
            x = x @ W[k] + b[k]
            if k < len(W) - 1: x = np.maximum(x, 0.01 * x)
            acts.append(x)
        return acts
    def run(s, t):
        return np.concatenate([forward(look(s[i:i + 65536], t[i:i + 65536], ahead))[-1] for i in range(0, len(s), 65536)])
    lo, hi = 45, F - ahead - 2
    ss, tt = np.meshgrid(np.arange(learn), np.arange(lo, hi), indexing='ij'); ss = ss.ravel(); tt = tt.ravel()
    y = Y[ss, tt]
    hot = np.flatnonzero(((y > 0) & (y < 9)).any(1))
    hard = None
    t0 = time.time()
    for step in range(steps):
        if step % 3000 == 1500 or step in (500,): # what it is wrong about comes more often
            sub = rng.choice(len(ss), 1500000, replace=False)
            z = run(ss[sub], tt[sub]); yy = y[sub]
            wrong = ((yy == 0) * np.maximum(z, -4)).max(1)
            hard = sub[np.argsort(-wrong)[:60000]]
        n = 3072
        pick = [hot[rng.integers(len(hot), size=n // 2)], rng.integers(len(ss), size=n // 4)]
        pick.append(hard[rng.integers(len(hard), size=n // 2)] if hard is not None else rng.integers(len(ss), size=n // 4))
        i = np.concatenate(pick)
        yy = y[i]
        want = np.where(yy == 1, 1.0, np.where(yy == 2, 0.6, 0.0)).astype(np.float32); count = (yy != 9).astype(np.float32)
        x = look(ss[i], tt[i], ahead)
        x = x * (1 + 0.06 * rng.standard_normal((len(x), 1)).astype(np.float32)) + 0.01 * rng.standard_normal(x.shape).astype(np.float32)
        a = forward(x)
        p = 1 / (1 + np.exp(-np.clip(a[-1], -30, 30)))
        g = (p - want) * count / len(x)
        grads = [None] * len(P)
        for k in range(len(W) - 1, -1, -1):
            grads[k] = a[k].T @ g + 2e-6 * W[k]; grads[len(W) + k] = g.sum(0)
            if k: g = (g @ W[k].T) * np.where(a[k] > 0, 1, 0.01).astype(np.float32)
        lr = 2e-3 * min(1, (step + 1) / 300) * (0.5 + 0.5 * np.cos(np.pi * step / steps)) + 2e-5
        for k in range(len(P)):
            M[k] += 0.1 * (grads[k] - M[k]); V[k] += 0.001 * (grads[k] ** 2 - V[k])
            P[k] -= lr * (M[k] / (1 - 0.9 ** (step + 1))) / (np.sqrt(V[k] / (1 - 0.999 ** (step + 1))) + 1e-8)
        if step % 2000 == 0: print(ahead, step, 'loss %.4f' % float(-(np.log(p + 1e-7) * want + np.log(1 - p + 1e-7) * (1 - want))[count > 0].mean()), '%.0f s' % (time.time() - t0), flush=True)
    # songs it never saw: peaks above a limit against the strokes
    for limit in (0.5, 0.6, 0.7, 0.8, 0.9):
        tell = []
        for k in range(2):
            found = strokes = right = given = 0
            for n in range(learn, songs):
                t = np.arange(lo, hi); z = run(np.full(len(t), n), t)[:, k]; q = 1 / (1 + np.exp(-z))
                top = np.flatnonzero((q > limit) & (q >= np.maximum.reduce([np.roll(q, d) for d in (-3, -2, -1, 1, 2, 3)])))
                yk = Y[n, t, k]; at = np.flatnonzero(yk == 1)
                strokes += len(at); given += len(top)
                found += sum(1 for a in at if len(top) and np.abs(top - a).min() <= 5); right += sum(1 for p_ in top if yk[p_] > 0 or (len(at) and np.abs(at - p_).min() <= 5))
            tell.append('%s found %.1f right %.1f' % (('kick', 'snare')[k], 100 * found / max(1, strokes), 100 * right / max(1, given)))
        print('ahead', ahead, 'limit', limit, ' | '.join(tell), flush=True)
    return W, b

def write(f, name, ahead, W, b):
    sizes = [w.shape[1] for w in W]
    f.write('struct %s {\n    static constexpr int kAhead = %d, kFirst = %d, kSecond = %d;\n' % (name, ahead, sizes[0], sizes[1]))
    for k in range(len(W)):
        for what, v in (('w', W[k].T.ravel()), ('b', b[k])):
            f.write('    static constexpr float %s%d[] = {' % (what, k) + ','.join(('%.4g' % x) + ('f' if any(c in '%.4g' % x for c in '.e') else '.f') for x in v) + '};\n')
    f.write('};\n')

from concurrent.futures import ThreadPoolExecutor
with ThreadPoolExecutor(2) as both: # numpy lets go of the lock while it multiplies
    a = both.submit(teach, 6, [128, 48], 1); b = both.submit(teach, 2, [128, 48], 2); full, fast = a.result(), b.result()
with open(out, 'w', newline='\n') as f:
    f.write('#pragma once\n// Made by tools/beattrain.py from made-up songs; not to be changed by hand. Rows are the weights of one node.\n')
    write(f, 'SureNet', 6, *full); write(f, 'FastNet', 2, *fast)
print('written')
