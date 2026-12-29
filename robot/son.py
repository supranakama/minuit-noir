"""Ambiance et bruitages 100 % synthétisés : nappes sourdes, silences avant les révélations, aucun droit d'auteur."""
import numpy as np
from scipy.signal import butter, fftconvolve, sosfilt

SR = 44100


def filt(x, f, k, o=2): return sosfilt(butter(o, f, k, fs=SR, output="sos"), x)
def tps(d): return np.arange(int(d * SR)) / SR


def env(n, a, r):
    e = np.ones(n); a, r = min(int(a * SR), n), min(int(r * SR), n)
    if a: e[:a] = np.linspace(0, 1, a)
    if r: e[-r:] *= np.linspace(1, 0, r)
    return e


class Bruits:
    def __init__(self, g): self.r = np.random.default_rng(g)
    def b(self, d): return self.r.standard_normal(int(d * SR))

    def choc(self):
        t = tps(3.4); s = sum(np.sin(2 * np.pi * np.cumsum(f * (1 + .10 * np.exp(-t * 3) + .012 * np.sin(2 * np.pi * (5 + k) * t))) / SR + 2.2 * np.sin(2 * np.pi * f * 1.41 * t) * np.exp(-t * 2)) for k, f in enumerate((311, 329, 466, 494, 622, 659, 932, 988))) / 6
        return .62 * filt(s, 6000, "low") * np.exp(-t * 1.5) + 1.0 * np.sin(2 * np.pi * (34 * t + 9 * (1 - np.exp(-t * 8)))) * np.exp(-t * 1.7) + .5 * filt(self.b(3.4), 1500, "high") * np.exp(-t * 10)

    def frappe(self):
        """Coup d'ouverture et coup final : aussi brutal que le choc, mais il laisse vite la place à la voix."""
        s = self.choc(); return s * np.exp(-np.arange(len(s)) / SR * 2.6)

    def rale(self):
        """Râle de gorge, saccadé, tout près de l'oreille."""
        t = tps(2.0); f = 27 + 9 * np.sin(2 * np.pi * .8 * t) + np.cumsum(self.r.normal(0, .02, len(t))) * .5; p = np.maximum(0, np.sin(2 * np.pi * np.cumsum(np.clip(f, 14, 48)) / SR)) ** 9
        return (filt(p * (1 + .5 * self.b(2.0)), [240, 900], "band") + .7 * filt(p * self.b(2.0), [900, 3000], "band")) * env(len(t), .15, .7)

    def craque(self):
        """Os ou bois qui craque, irrégulier."""
        s = np.zeros(int(1.5 * SR)); k = .03
        while k < 1.2:
            q = tps(.05); c = filt(self.b(.05), [500, 4200], "band") * np.exp(-q * self.r.uniform(90, 190)) * self.r.uniform(.4, 1); i = int(k * SR); s[i:i + len(c)] += c; k += self.r.choice([.03, .05, .09, .28], p=[.35, .3, .2, .15])
        return s

    def montee(self, d=2.2):
        t = tps(d); k = t / d; return (filt(self.b(d), [300, 5000], "band") * .6 + .3 * np.sin(2 * np.pi * np.cumsum(90 * 2 ** (k * 2.6)) / SR) + .3 * np.sin(2 * np.pi * np.cumsum(95 * 2 ** (k * 2.6)) / SR)) * k ** 3

    def coup(self):
        t = tps(2.8); return np.sin(2 * np.pi * (31 * t + 5 * (1 - np.exp(-t * 11)))) * np.exp(-t * 1.6) + .25 * filt(self.b(2.8), 260, "low") * 4 * np.exp(-t * 5)

    def coup_sourd(self):
        t = tps(3.2); s = sum(np.sin(2 * np.pi * f * t * (1 - .015 * t) + k) for k, f in enumerate((58, 61.5, 87, 116, 123))) / 5; return s * np.minimum(t / .03, 1) * np.exp(-t * 1.1) + .10 * filt(self.b(3.2), [1200, 3800], "band") * np.exp(-t * 2.4)

    def coeur(self, d):
        s = np.zeros(int((d + 1) * SR)); k = .06
        while k < d:
            for dt, g in ((0, 1), (.23, .7)): t = tps(.3); c = np.sin(2 * np.pi * (56 * t - 38 * t * t)) * np.exp(-t * 14) * g; i = int((k + dt) * SR); s[i:i + len(c)] += c
            k += .86
        return s

    def vibre(self):
        t = tps(1.7); g = ((t % .85) < .5).astype(float); g = np.convolve(g, np.ones(600) / 600, "same"); return filt(np.sign(np.sin(2 * np.pi * 152 * t)) * (.7 + .3 * np.sin(2 * np.pi * 27 * t)), [110, 1500], "band") * g

    def verrou(self):
        s = np.zeros(int(1.1 * SR))
        for k, f in ((.05, 1900), (.17, 1300), (.62, 900)):
            t = tps(.16); c = (np.sin(2 * np.pi * f * t) + .7 * np.sin(2 * np.pi * f * 1.73 * t) + filt(self.b(.16), 1500, "high")) * np.exp(-t * 48); i = int(k * SR); s[i:i + len(c)] += c
        return s

    def pas(self, d):
        s = np.zeros(int((d + 1) * SR)); k = .1
        while k < d:
            t = tps(.2); c = filt(self.b(.2), [70, 700], "band") * np.exp(-t * 28) + .8 * np.sin(2 * np.pi * 74 * t) * np.exp(-t * 26); i = int(k * SR); s[i:i + len(c)] += c * (.7 + .4 * self.r.random())
            if self.r.random() < .3: t = tps(.35); c = np.sin(2 * np.pi * np.cumsum(420 + 260 * t) / SR) * np.sign(np.sin(2 * np.pi * 38 * t)) * env(len(t), .05, .2) * .12; s[i:i + len(c)] += c
            k += .58
        return s

    def goutte(self):
        s = np.zeros(int(2.4 * SR))
        for k in (.1, 1.15): t = tps(.25); c = np.sin(2 * np.pi * (900 * t + 1400 * t * t)) * np.exp(-t * 26); i = int(k * SR); s[i:i + len(c)] += c
        return s

    def souffle(self, d):
        t = tps(d); return filt(self.b(d), [380, 2300], "band") * (.5 - .5 * np.cos(2 * np.pi * t / 2.1)) ** 2 * env(len(t), .2, .4)

    def glisse(self):
        t = tps(2.1); return filt(self.b(2.1), [160, 1500], "band") * (.6 + .4 * np.sin(2 * np.pi * 17 * t) * np.sin(2 * np.pi * 2.3 * t)) * env(len(t), .3, .3)

    def grince(self):
        t = tps(2.4); f = 210 + 150 * np.sin(2 * np.pi * .33 * t) + 18 * np.sin(2 * np.pi * 5 * t); g = np.maximum(0, np.sin(2 * np.pi * np.cumsum(15 + 12 * np.sin(2 * np.pi * .5 * t)) / SR)) ** 3
        return filt(np.sign(np.sin(2 * np.pi * np.cumsum(f) / SR)) * g, [300, 3200], "band") * env(len(t), .2, .8)

    def sirene(self):
        t = tps(4); return filt(np.sin(2 * np.pi * np.cumsum(560 + 250 * np.sin(2 * np.pi * .3 * t)) / SR), 1100, "low") * env(len(t), 1, 1.8)

    def toc(self):
        s = np.zeros(int(1.6 * SR))
        for k in (0, .36, .72): t = tps(.25); c = (np.sin(2 * np.pi * 128 * t) + .6 * np.sin(2 * np.pi * 214 * t)) * np.exp(-t * 26) + .4 * filt(self.b(.25), [300, 1800], "band") * np.exp(-t * 60); i = int(k * SR); s[i:i + len(c)] += c
        return s

    def cri(self):
        t = tps(1.7); f = 760 + 380 * np.exp(-((t - .4) / .3) ** 2) + 50 * np.sin(2 * np.pi * 9 * t); ph = 2 * np.pi * np.cumsum(f) / SR; return filt(sum(np.sin(ph * k) / k for k in range(1, 7)) + .7 * self.b(1.7), [700, 5200], "band") * env(len(t), .05, 1)

    def pluie(self, d): return filt(self.b(d), [900, 7000], "band") * env(int(d * SR), .5, .6)


def courbe(t, duree, choc):
    """Tension de 0 à 1 : elle monte sans relâche jusqu'à la révélation, retombe à peine, puis remonte jusqu'à la fin."""
    t = np.asarray(t, float); c = choc if choc else duree * .75; a = .32 + .68 * np.clip(t / c, 0, 1) ** 1.7; b = .55 + .45 * np.clip((t - c) / max(duree - c, 1), 0, 1) ** 1.2
    return np.where(t < c, a, b)


def battements(duree, choc, silences):
    """Heures des battements de cœur : discrets puis de plus en plus rapides (58 à 135 par minute)."""
    out, t = [], 1.6
    while t < duree - .5:
        k = float(courbe(t, duree, choc))
        if not any(a <= t < b for a, b in silences): out.append(t)
        t += 60 / (56 + 80 * k ** 1.3)
    return out


def nappe(d, g, silences, choc, coeur):
    """Bourdon, cordes dissonantes qui grimpent, cœur qui accélère, tic-tac : tout se coupe net juste avant la révélation."""
    r = np.random.default_rng(g); n = int(d * SR); t = np.arange(n) / SR; f = r.choice([43.65, 46.25, 41.2, 49.0]); k = courbe(t, d, choc); out = []; c0 = choc if choc else d * .75
    ph = 2 * np.pi * np.cumsum(1 + .30 * np.clip((t - c0 + 17) / 17, 0, 1) ** 2 * (t < c0)) / SR  # la dernière montée : les cordes glissent vers l'aigu
    for c in range(2):
        s = sum(np.sin(2 * np.pi * f * m * t + r.uniform(0, 6) + 1.2 * np.sin(2 * np.pi * r.uniform(.03, .09) * t)) * a for m, a in ((1, 1), (1.006, .8), (1.498, .35), (2.003, .4), (3.0, .12)))
        v = filt(r.standard_normal(n), [140, 520], "band") * (.55 + .45 * np.sin(2 * np.pi * .07 * t + c)) * .9
        trem = .62 + .38 * np.sin(2 * np.pi * np.cumsum(5 + 6 * k) / SR + c)
        cordes = sum((np.sin(ph * f * m + q) + .5 * np.sin(2 * ph * f * m) + .3 * np.sin(3 * ph * f * m)) * a for q, (m, a) in enumerate(((8, 1), (8.476, .9), (11.31, .7), (16.05, .5), (16.95, .45)))) * trem * k ** 2.4 * .105
        aigu = sum(np.sin(ph * f * m + 3 * np.sin(2 * np.pi * .13 * t + m)) for m in (48.0, 50.9, 53.8)) * np.clip((k - .55) / .45, 0, 1) ** 2 * .035
        out.append(s * .30 * (.7 + .55 * k) + v * (.22 + .22 * k) + filt(cordes, 3200, "low") + aigu)
    s = np.stack(out)
    for b in coeur:
        kb = float(courbe(b, d, choc))
        for dt, a in ((0, 1.), (.17 + .06 * (1 - kb), .65)): q = tps(.32); w = np.sin(2 * np.pi * (52 * q - 34 * q * q)) * np.exp(-q * 13) * a * (.18 + .95 * kb); i = int((b + dt) * SR); w = w[:max(n - i, 0)]; s[:, i:i + len(w)] += w
    x = 3.5  # tic-tac d'horloge, à peine audible au début
    while x < c0 - .3:
        kb = float(courbe(x, d, choc)); q = tps(.05); w = (np.sin(2 * np.pi * 2300 * q) + .6 * np.sin(2 * np.pi * 3700 * q)) * np.exp(-q * 160) * (.03 + .10 * kb); i = int(x * SR); s[int(x * 2) % 2, i:i + len(w)] += w; x += .5
    p = np.ones(n)
    for a, b in silences: i, j = int(max(a, 0) * SR), int(min(b, d) * SR); p[i:j] = .0
    p = np.convolve(p, np.ones(2600) / 2600, "same"); return s * p * env(n, .03, .12)


def reverb(x, d, g, gr):
    r = np.random.default_rng(gr); t = tps(d); o = []
    for c in range(2): ir = filt(r.standard_normal(len(t)), 3600, "low") * np.exp(-t * 6.9 / d); ir /= np.sqrt((ir ** 2).sum()); o.append(x[c] + g * fftconvolve(x[c], ir)[:x.shape[1]])
    return np.stack(o)


VOL = dict(coup=.85, coup_sourd=.85, coeur=.30, vibre=.26, verrou=.22, pas=.30, goutte=.12, souffle=.15, glisse=.26, grince=.17, sirene=.07, toc=.45, cri=.28, pluie=.08, frappe=1.15, rale=.24, craque=.26)


def mixer(duree, voix, plans, graine, choc=None, coeur=(), silences=()):
    n = int(duree * SR); B = Bruits(graine); fx = np.zeros((2, n)); v = np.zeros(n); i = int(voix[0] * SR); v[i:i + len(voix[1])] = voix[1][:n - i]

    def poser(s, q, g, pan=0.):
        i = int(q * SR); s = np.asarray(s, float)
        if i < 0: s, i = s[-i:], 0
        s = s[:max(n - i, 0)]; m = np.abs(s).max() if len(s) else 0
        if m > 0: s = s / m * g; fx[0, i:i + len(s)] += s * (1 - max(pan, 0)); fx[1, i:i + len(s)] += s * (1 + min(pan, 0))
    for p in plans:
        d, l = p["t0"], p["t1"] - p["t0"]; q = d + l * p.get("bascule", .5) if p.get("alt") else d + .05
        for c in p.get("coupes", []): poser(B.coup(), c, .60)
        for s in p.get("sons", []):
            if s == "silence": continue
            elif s == "choc": poser(B.montee(), q - 2.2, .26); poser(B.choc(), q, 1.7)
            elif s in ("coeur", "pas", "souffle", "pluie"): poser(getattr(B, s)(l), d, VOL[s], B.r.uniform(-.35, .35))
            elif s == "frappe": poser(B.frappe(), q if p.get("alt") else 0. if p is plans[0] else q, VOL[s])
            elif s in ("coup", "coup_sourd"): poser(getattr(B, s)(), q, VOL[s])
            elif s in VOL: poser(getattr(B, s)(), q if p.get("alt") and s == "grince" else d + .1, VOL[s], B.r.uniform(-.4, .4))
    niv = np.sqrt(np.convolve(v ** 2, np.ones(8000) / 8000, "same")); duck = np.convolve(1 - .42 * np.clip(niv / .08, 0, 1), np.ones(12000) / 12000, "same")
    return np.tanh(reverb(np.stack([v, v]), .9, .07, 3) * 1.0 + nappe(duree, graine, silences, choc, coeur) * .60 * duck + reverb(fx, 2.4, .32, 5)).astype(np.float32)
