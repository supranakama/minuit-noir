"""Musique et bruitages 100 % synthétisés : aucun droit d'auteur, aucun fichier à télécharger."""
import numpy as np
from scipy.signal import butter, fftconvolve, sosfilt

SR = 44100


def filt(x, f, kind, o=2):
    return sosfilt(butter(o, f, kind, fs=SR, output="sos"), x)


def tps(d):
    return np.arange(int(d * SR)) / SR


def env(n, a, r):
    e = np.ones(n)
    a, r = min(int(a * SR), n), min(int(r * SR), n)
    if a: e[:a] = np.linspace(0, 1, a)
    if r: e[-r:] *= np.linspace(1, 0, r)
    return e


class Bruits:
    def __init__(self, graine):
        self.r = np.random.default_rng(graine)

    def bruit(self, d):
        return self.r.standard_normal(int(d * SR))

    def choc(self):
        t = tps(2.6)
        s = sum(np.sign(np.sin(2 * np.pi * f * t * (1 + 0.03 * np.sin(2 * np.pi * 7 * t)))) for f in (233, 247, 370, 392, 523, 554, 831)) / 7
        s = filt(s, 5200, "low") * np.exp(-t * 2.1)
        boum = np.sin(2 * np.pi * (38 * t + 26 * (1 - np.exp(-t * 9)) / 9 * 3)) * np.exp(-t * 2.4)
        return 0.75 * s + 0.95 * boum + 0.5 * filt(self.bruit(2.6), 1800, "high") * np.exp(-t * 9)

    def montee(self, d=1.6):
        t = tps(d); k = t / d
        ph = 2 * np.pi * np.cumsum(180 * 2 ** (k * 2.2)) / SR
        return (0.35 * np.sin(ph) + 0.35 * np.sin(ph * 1.06) + 0.30 * filt(self.bruit(d), 2500, "high")) * k ** 2.6

    def souffle_coupe(self):
        t = tps(0.45)
        return filt(self.bruit(0.45), [500, 4200], "band") * np.sin(np.pi * t / 0.45) ** 3

    def boum(self):
        t = tps(1.6)
        return np.sin(2 * np.pi * (44 * t - 8 * t * t)) * np.exp(-t * 2.8)

    def toc(self):
        s = np.zeros(int(1.6 * SR))
        for k in (0.0, 0.32, 0.64):
            t = tps(0.25); c = (np.sin(2 * np.pi * 145 * t) + 0.6 * np.sin(2 * np.pi * 231 * t)) * np.exp(-t * 26) + 0.4 * filt(self.bruit(0.25), [300, 1800], "band") * np.exp(-t * 60)
            i = int(k * SR); s[i:i + len(c)] += c
        return s

    def coeur(self, d):
        s = np.zeros(int(d * SR) + SR); k = 0.1
        while k < d:
            for dt, g in ((0, 1), (0.23, 0.7)):
                t = tps(0.28); c = np.sin(2 * np.pi * (58 * t - 40 * t * t)) * np.exp(-t * 15) * g
                i = int((k + dt) * SR); s[i:i + len(c)] += c
            k += 0.86
        return s

    def sonnerie(self):
        t = tps(2.2); g = ((t % 1.1) < 0.7) * 1.0
        return filt((np.sin(2 * np.pi * 440 * t) + np.sin(2 * np.pi * 554 * t) * (np.sin(2 * np.pi * 11 * t) > 0)) * g, 3000, "low") * 0.45

    def pas(self, d):
        s = np.zeros(int(d * SR) + SR); k = 0.15
        while k < d:
            t = tps(0.16); c = filt(self.bruit(0.16), [90, 900], "band") * np.exp(-t * 34) + 0.7 * np.sin(2 * np.pi * 82 * t) * np.exp(-t * 30)
            i = int(k * SR); s[i:i + len(c)] += c * (0.8 + 0.3 * self.r.random()); k += 0.52
        return s

    def souffle(self, d):
        t = tps(d)
        return filt(self.bruit(d), [450, 2600], "band") * (0.5 - 0.5 * np.cos(2 * np.pi * t / 1.7)) ** 2 * env(len(t), .1, .3)

    def grince(self):
        t = tps(1.9); f = 260 + 170 * np.sin(2 * np.pi * 0.45 * t) + 25 * np.sin(2 * np.pi * 6 * t)
        ph = 2 * np.pi * np.cumsum(f) / SR; g = 0.5 + 0.5 * np.sign(np.sin(2 * np.pi * np.cumsum(17 + 14 * np.sin(2 * np.pi * .6 * t)) / SR))
        return filt(np.sign(np.sin(ph)) * filt(g, 220, "low"), [400, 3800], "band") * env(len(t), .15, .5)

    def verre(self):
        t = tps(1.3); s = filt(self.bruit(1.3), 3000, "high") * np.exp(-t * 11)
        for _ in range(16):
            f, k = self.r.uniform(2200, 7800), self.r.uniform(0, .4); s += 0.25 * np.sin(2 * np.pi * f * t) * np.exp(-np.maximum(t - k, 0) * 17) * (t > k)
        return s

    def cri(self):
        t = tps(1.5); f = 820 + 340 * np.exp(-((t - .35) / .25) ** 2) + 45 * np.sin(2 * np.pi * 9 * t) + 30 * filt(self.bruit(1.5), 60, "low") * 20
        ph = 2 * np.pi * np.cumsum(f) / SR; s = sum(np.sin(ph * k) / k for k in range(1, 7))
        return filt(s + .6 * self.bruit(1.5), [700, 5200], "band") * env(len(t), .05, .8)

    def tonnerre(self):
        t = tps(3.2)
        return filt(self.bruit(3.2), 170, "low", 3) * 5 * (np.exp(-t * 1.5) + .6 * np.exp(-((t - .7) / .25) ** 2)) + .35 * filt(self.bruit(3.2), 1500, "high") * np.exp(-t * 15)

    def pluie(self, d):
        return filt(self.bruit(d), [900, 7500], "band") * env(int(d * SR), .5, .5)

    def sirene(self):
        t = tps(3.4); f = 620 + 330 * np.sin(2 * np.pi * .42 * t); ph = 2 * np.pi * np.cumsum(f) / SR
        return filt(np.sin(ph) + .4 * np.sin(2 * ph), 1700, "low") * env(len(t), .6, 1.2)

    def priere(self, d):
        """Murmure de prière lointain : voix soufflées, sans mots."""
        t = tps(d); s = np.zeros(len(t))
        for f0, k in ((98, 5.1), (110, 4.3), (131, 5.7)):
            syl = np.maximum(0, np.sin(2 * np.pi * k * t / 2 + self.r.uniform(0, 6))) ** 1.5 * (.6 + .4 * np.sin(2 * np.pi * .23 * t + f0)); ph = 2 * np.pi * np.cumsum(f0 * (1 + .02 * np.sin(2 * np.pi * .9 * t))) / SR
            s += sum(np.sin(ph * h) / h ** .7 for h in range(1, 14)) * syl
        return filt(filt(s, [260, 1100], "band") + .5 * filt(self.bruit(d), [1500, 3500], "band") * .2, 1800, "low") * env(len(t), .3, .5)

    def comptine(self):
        s = np.zeros(int(4.2 * SR))
        for i, n in enumerate([76, 72, 74, 71, 72, 69, 68, 69]):
            c = carillon(n, 1.6); j = int(i * .33 * SR); s[j:j + len(c)] += c[:len(s) - j]
        return s


def carillon(note, d):
    t = tps(d); f = 440 * 2 ** ((note - 69) / 12)
    return (np.sin(2 * np.pi * f * t) + .45 * np.sin(2 * np.pi * f * 3.01 * t) * np.exp(-t * 5) + .2 * np.sin(2 * np.pi * f * 5.4 * t) * np.exp(-t * 11)) * np.exp(-t * 2.6)


def musique(d, graine, chocs):
    """Petite musique de fond : nappe grave + boîte à musique en mineur, qui monte jusqu'à la chute."""
    r = np.random.default_rng(graine); n = int(d * SR); t = np.arange(n) / SR; base = r.choice([45, 43, 47, 40])
    f0 = 440 * 2 ** ((base - 12 - 69) / 12)
    nappe = sum(np.sin(2 * np.pi * f0 * m * t + r.uniform(0, 6) + 1.5 * np.sin(2 * np.pi * .07 * k * t)) / (1 + k) for k, m in enumerate((1, 1.005, 2.0, 2.99, 3.18, 4.02), 1))
    vent = filt(r.standard_normal(n), [180, 700], "band") * (.6 + .4 * np.sin(2 * np.pi * .09 * t))
    fond = np.stack([nappe * .16 + vent * .05, np.roll(nappe, 500) * .16 + np.roll(vent, 9000) * .05])
    gamme = [0, 2, 3, 5, 7, 8, 11, 12, 14, 15]; mel = np.zeros((2, n + 3 * SR)); pas = 60 / r.uniform(66, 80) / 2
    motif = [int(r.choice([0, 2, 4, 5, 7, 6])) if r.random() > .3 else None for _ in range(8)]; k = 0; x = .4
    while x < d - 1:
        deg = motif[k % 8]
        if k % 32 >= 24 and deg is not None: deg = min(deg + 1, 9)
        if deg is not None:
            c = carillon(base + 24 + gamme[deg] + (1 if r.random() < .05 else 0), 2.2) * r.uniform(.5, .9); j = int(x * SR); p = r.uniform(.3, .7)
            mel[0, j:j + len(c)] += c[:mel.shape[1] - j] * (1 - p); mel[1, j:j + len(c)] += c[:mel.shape[1] - j] * p
        if k % 8 == 0:
            c = carillon(base + (0 if k % 16 == 0 else -4), 2.4); j = int(x * SR); mel[:, j:j + len(c)] += c[:mel.shape[1] - j] * .7
        k += 1; x += pas
    tension = t / d; puls = np.sin(2 * np.pi * f0 * t) * np.maximum(0, np.sin(2 * np.pi * (.8 + .5 * tension) * t)) ** 6 * tension ** 1.5
    s = fond * (.7 + .6 * tension) + mel[:, :n] * .13 + puls * .22
    for c in chocs:  # silence juste avant chaque frayeur
        g = np.ones(n); a, b = int(max(c - .55, 0) * SR), int(min(c + .05, d) * SR); g[a:b] = .06; g = np.convolve(g, np.ones(1500) / 1500, "same"); s = s * g
    return s * env(n, 1, 2)


def reverb(x, d=1.6, g=.25, graine=1):
    r = np.random.default_rng(graine); t = tps(d); out = []
    for c in range(2):
        ir = filt(r.standard_normal(len(t)), 4200, "low") * np.exp(-t * 4.2); ir /= np.sqrt((ir ** 2).sum())
        out.append(x[c] + g * fftconvolve(x[c], ir)[:x.shape[1]])
    return np.stack(out)


def mixer(duree, voix, plans, graine):
    """voix = [(début, signal)], plans = [dict(debut, duree, effets, nouveau, premier)]"""
    n = int(duree * SR); B = Bruits(graine); sfx = np.zeros((2, n)); v = np.zeros(n)

    def poser(s, quand, g, pan=0.):
        i = int(quand * SR)
        if i < 0: s, i = s[-i:], 0
        s = np.asarray(s)[:max(n - i, 0)]; m = np.abs(s).max() if len(s) else 0
        if m > 0:
            s = s / m * g; sfx[0, i:i + len(s)] += s * (1 - max(pan, 0)); sfx[1, i:i + len(s)] += s * (1 + min(pan, 0))
    for d, s in voix:
        i = int(d * SR); s = s[:max(n - i, 0)]; v[i:i + len(s)] += s
    chocs = []
    for p in plans:
        d, L, e = p["debut"], p["duree"], p["effets"]; pan = B.r.uniform(-.5, .5)
        if "choc" in e:
            chocs.append(d); poser(B.montee(), d - 1.6, .22); poser(B.choc(), d, .80)
        elif p["nouveau"]: poser(B.boum(), d, .42); poser(B.souffle_coupe(), d - .22, .16, pan)
        else: poser(B.souffle_coupe(), d - .2, .09, pan)
        if "toc" in e: poser(B.toc(), d + .1, .5, pan)
        if "coeur" in e: poser(B.coeur(L), d, .5)
        if "sonnerie" in e: poser(B.sonnerie(), d, .2, pan)
        if "pas" in e: poser(B.pas(L), d, .3, pan)
        if "souffle" in e: poser(B.souffle(L), d, .17, pan)
        if "grince" in e or ("porte" in e and p["premier"]): poser(B.grince(), d + .3, .15, pan)
        if "verre" in e: poser(B.verre(), d + .05, .35, pan)
        if "cri" in e: poser(B.cri(), d + .05, .3)
        if "eclair" in e: poser(B.tonnerre(), d + .3, .5)
        if "pluie" in e: poser(B.pluie(L + .6), d - .3, .10)
        if "sirene" in e: poser(B.sirene(), d, .16, pan)
        if "priere" in e: poser(B.priere(L), d, .13)
        if "boum" in e: poser(B.boum(), d + .15, .55); poser(B.toc()[:int(.3 * SR)], d + .15, .35, pan)
        if "comptine" in e: poser(B.comptine(), d, .22, pan)
        if "apparait" in e and "choc" not in e: poser(B.boum(), d + L * .42, .6)
        if "noir" in e: poser(B.boum(), d + L * .45, .5)
    mus = musique(duree, graine, chocs); niv = np.sqrt(np.convolve(v ** 2, np.ones(6000) / 6000, "same")); duck = 1 - .55 * np.clip(niv / .08, 0, 1)
    duck = np.convolve(duck, np.ones(9000) / 9000, "same")
    voie = reverb(np.stack([v, v]), 1.1, .10, 3)
    m = voie + mus * .55 * duck + reverb(sfx, 1.8, .3, 5)
    return np.tanh(m * 1.05).astype(np.float32)
