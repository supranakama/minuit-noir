"""Donne vie à une illustration : caméra 2,5D grâce à la profondeur, lumière, brume, poussière, apparitions, image de caméra de surveillance."""
import cv2
import numpy as np

L, H, FPS = 1080, 1920, 30
MARGE = 1.10  # l'image est un peu plus grande que l'écran, pour que la caméra puisse bouger


def adoucir(u):
    u = np.clip(u, 0, 1); return u * u * (3 - 2 * u)


def bruit1(t, g, v=1.0):
    """Bruit lisse à une dimension, entre -1 et 1."""
    return (np.sin(t * v * 1.31 + g) + np.sin(t * v * 2.17 + g * 1.7) * .6 + np.sin(t * v * 3.73 + g * 2.9) * .35) / 1.95


def nuage(h, l, graine, ech=6, octaves=4):
    r = np.random.default_rng(graine); s = np.zeros((h, l), np.float32); a = 1.0; tot = 0
    for o in range(octaves):
        n = r.random((max(ech * 2 ** o * h // l, 2), ech * 2 ** o), np.float32); n[:, -1] = n[:, 0]
        s += a * cv2.resize(n, (l, h), interpolation=cv2.INTER_CUBIC); tot += a; a *= .5
    return s / tot


class Image:
    """Illustration + profondeur (1 = tout près, 0 = au fond), mises à la taille de travail."""

    def __init__(self, bgr, prof=None):
        h, l = bgr.shape[:2]; self.l, self.h = int(L * MARGE), int(H * MARGE)
        k = max(self.l / l, self.h / h); g = cv2.resize(bgr, (int(np.ceil(l * k)), int(np.ceil(h * k))), interpolation=cv2.INTER_LANCZOS4 if k > 1 else cv2.INTER_AREA)
        x, y = (g.shape[1] - self.l) // 2, (g.shape[0] - self.h) // 2; g = g[y:y + self.h, x:x + self.l]
        fl = cv2.GaussianBlur(g, (0, 0), 1.6); self.bgr = cv2.addWeighted(g, 1.55, fl, -.55, 0)
        if prof is None: d = np.tile(np.linspace(.15, .85, 480, dtype=np.float32)[:, None], (1, 270))
        else:
            d = cv2.resize(prof.astype(np.float32), (int(np.ceil(l * k)) // 4, int(np.ceil(h * k)) // 4), interpolation=cv2.INTER_AREA)[y // 4:(y + self.h) // 4, x // 4:(x + self.l) // 4]
        a, b = np.percentile(d, (2, 98)); d = np.clip((d - a) / max(b - a, 1e-5), 0, 1)
        d = cv2.dilate(d, np.ones((7, 7), np.uint8)); d = cv2.GaussianBlur(d, (0, 0), 3.2)  # bords étirés côté fond : pas de déchirure
        self.d = cv2.resize(d, (L // 4, H // 4), interpolation=cv2.INTER_AREA)


MOUV = {  # zoom début, zoom fin, décalage x début->fin, y début->fin, avancée 3D début->fin
    "avance": (1.00, 1.07, 0, 0, 0, 0, 0, .17), "recule": (1.08, 1.00, 0, 0, 0, 0, .17, 0), "gauche": (1.05, 1.07, 46, -46, 0, 0, .05, .08), "droite": (1.05, 1.07, -46, 46, 0, 0, .05, .08),
    "haut": (1.05, 1.08, 0, 0, 52, -40, .04, .08), "bas": (1.05, 1.08, 0, 0, -40, 52, .04, .08), "fixe": (1.02, 1.035, 6, -6, 0, 0, .02, .04), "vite": (1.00, 1.18, 0, 0, 0, 0, 0, .18),
}
_gy, _gx = np.mgrid[0:H // 4, 0:L // 4].astype(np.float32); _gx = _gx * 4 + 1.5 - L / 2; _gy = _gy * 4 + 1.5 - H / 2


def camera(im, bgr, mv, u, t, g, fx, foyer, serre=1.0):
    z0, z1, x0, x1, y0, y1, a0, a1 = MOUV[mv]; e = .35 * adoucir(u) + .65 * u if mv != "vite" else adoucir(min(u * 1.6, 1)) ** .7
    z = (z0 + (z1 - z0) * e) * serre; ox = x0 + (x1 - x0) * e; oy = y0 + (y1 - y0) * e; av = a0 + (a1 - a0) * e
    m = 1.0 if "tremble" not in fx else 3.4; v = 1.0 if "tremble" not in fx else 5.5
    px = bruit1(t, g, v) * 7 * m; py = bruit1(t, g + 40, v * 1.1) * 8 * m; ox += bruit1(t, g + 9, .6) * 9
    if "choc" in fx: k = np.exp(-t * 5.5); px += 42 * k * np.sin(t * 71 + g); py += 36 * k * np.sin(t * 83); z *= 1 + .16 * (1 - np.exp(-t * 9)); av += .10 * (1 - np.exp(-t * 9))
    if "coeur" in fx: b = (t % .86); z *= 1 + .016 * (np.exp(-((b - .06) / .05) ** 2) + .7 * np.exp(-((b - .29) / .05) ** 2))
    if "souffle" in fx: z *= 1 + .008 * np.sin(t * 2.4)
    z, av, ox, oy, px, py = (float(q) for q in (z, av, ox, oy, px, py)); cx, cy = (foyer[0] - .5) * L, (foyer[1] - .5) * H; d = im.d; X, Y = _gx, _gy
    for _ in range(2):  # la profondeur est relue à l'endroit visé
        s = 1 / (z * (1 + av * (d - .25))); mx = cx + (X - cx) * s - (ox * (d - .4) * 2.1 + px); my = cy + (Y - cy) * s - (oy * (d - .4) * 2.1 + py)
        if _ == 0: d = cv2.remap(im.d, ((mx + L / 2) / 4).astype(np.float32), ((my + H / 2) / 4).astype(np.float32), cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
    r = float(.012 * bruit1(t, g + 3, .5) * (1 if m == 1 else 2.6)); mx, my = mx - my * r, my + mx * r
    mx = cv2.resize(mx, (L, H)) + im.l / 2; my = cv2.resize(my, (L, H)) + im.h / 2
    return cv2.remap(bgr, mx.astype(np.float32), my.astype(np.float32), cv2.INTER_LINEAR, borderMode=cv2.BORDER_REFLECT_101), d


class Atmosphere:
    """Couches communes à toute la vidéo : brume, poussière, grain, vignette."""

    def __init__(self, graine):
        r = np.random.default_rng(graine); self.n1, self.n2 = nuage(H // 4, L // 2, graine), nuage(H // 4, L // 2, graine + 1, 9)
        self.grain = [np.clip(cv2.GaussianBlur(r.normal(0, 1, (H // 2 + 64, L // 2 + 64)).astype(np.float32), (0, 0), .7) * 11 + 128, 0, 255).astype(np.uint8) for _ in range(5)]
        y, x = np.mgrid[0:H // 4, 0:L // 4].astype(np.float32); q = ((x / (L / 4) - .5) / .74) ** 2 + ((y / (H / 4) - .47) / .70) ** 2; self.vig = np.clip(1.08 - .62 * q ** 1.4, .30, 1).astype(np.float32)
        self.x, self.y = x * 4, y * 4; self.p = r.random((70, 5)); self.r = r
        t = np.arange(256) / 255; c = np.clip(t ** .74 * 1.06, 0, 1); c = c * c * (3 - 2 * c) * .35 + c * .65  # contraste, noirs profonds légèrement bleutés
        self.lut = np.stack([np.clip(c * .97 + .020 * (1 - c), 0, 1), np.clip(c * .975 + .006 * (1 - c), 0, 1), np.clip(c * 1.02, 0, 1)], -1)[None] * 255
        self.lut = self.lut.astype(np.uint8)

    def brume(self, t, d, force):
        l = L // 4; a = int(t * 9) % l; b = int(t * 15 + 70) % l
        n = self.n1[:, a:a + l] * .6 + self.n2[:, l - b:2 * l - b] * .4 if b else self.n1[:, a:a + l]
        return np.clip(n - .42, 0, 1) * 2.0 * (1 - .8 * d) * force


def poussiere(img, atm, t, lum):
    for a, b, c, e, f in atm.p:
        x = (a * L + 40 * np.sin(t * (.2 + c * .5) + b * 20) + t * 14 * (c - .3)) % L; y = (b * H - t * (8 + 26 * c)) % H; s = 1.0 + 3.2 * c * c
        g = float((.25 + .75 * np.sin(t * (.6 + e) + f * 20) ** 2) * (70 + 90 * e) * lum)
        if g > 14: cv2.circle(img, (int(x * 8), int(y * 8)), int(s * 8), (g * .75, g * .9, g), -1, cv2.LINE_AA, 3)


def surveillance(img, t0, t, texte, r):
    t = t + t0
    """Image de caméra cachée : basse définition, vert-gris, lignes, date incrustée."""
    p = cv2.resize(img, (L // 5, H // 5), interpolation=cv2.INTER_AREA); g = cv2.cvtColor(p, cv2.COLOR_BGR2GRAY); g = cv2.LUT(g, np.clip((np.arange(256) / 255) ** .72 * 235 + 12, 0, 255).astype(np.uint8))
    g = np.clip(g.astype(np.int16) + r.normal(0, 13, g.shape).astype(np.int16), 0, 255).astype(np.uint8)
    if r.random() < .10: y = int(r.integers(0, H // 5 - 30)); k = int(r.integers(4, 26)); g[y:y + k] = np.roll(g[y:y + k], int(r.integers(-16, 16)), 1)
    b = int((t * 60) % (H // 5 + 60)) - 40; g[max(b, 0):max(b + 34, 0)] = np.clip(g[max(b, 0):max(b + 34, 0)].astype(np.int16) + 16, 0, 255)
    g = cv2.resize(g, (L, H), interpolation=cv2.INTER_LINEAR); g[::4] = (g[::4] * .72).astype(np.uint8); o = cv2.merge([(g * .86).astype(np.uint8), g, (g * .84).astype(np.uint8)])
    for (x, y, s) in ((70, 250, f"CAM 02  {texte}"), (70, 320, "02:%02d:%02d" % (13 + int(t) // 60, (41 + int(t)) % 60))): cv2.putText(o, s, (x, y), cv2.FONT_HERSHEY_DUPLEX, 1.5, (225, 240, 225), 3, cv2.LINE_AA)
    if int(t * 2) % 2 == 0: cv2.circle(o, (L - 110, 238), 17, (40, 40, 235), -1, cv2.LINE_AA)
    return o


def melange(a, b, u, flots=None):
    """Passe d'une image à sa variante ; les petits gestes (tête, yeux, porte) sont vraiment animés par flux optique."""
    if flots is None: return cv2.addWeighted(a, 1 - u, b, u, 0)
    f, h, mx, my = flots; w1 = cv2.remap(a, mx - f[..., 0] * u, my - f[..., 1] * u, cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE); w2 = cv2.remap(b, mx - h[..., 0] * (1 - u), my - h[..., 1] * (1 - u), cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
    return cv2.addWeighted(w1, 1 - u, w2, u, 0)


def flux(a, b):
    k = 3; p = lambda x: cv2.cvtColor(cv2.resize(x, None, fx=1 / k, fy=1 / k, interpolation=cv2.INTER_AREA), cv2.COLOR_BGR2GRAY); A, B = p(a), p(b)
    c = cv2.DISOpticalFlow_create(cv2.DISOPTICAL_FLOW_PRESET_MEDIUM); h, l = a.shape[:2]; g = lambda f: cv2.resize(cv2.GaussianBlur(f, (0, 0), 4), (l, h)) * k
    y, x = np.mgrid[0:h, 0:l].astype(np.float32); return g(c.calc(A, B, None)), g(c.calc(B, A, None)), x, y


def plan(im, n, mv, fx, graine, atm, alt=None, bascule=.5, foyer=(.5, .45), geste=False, texte="CUISINE", debut_noir=False, t_abs=0., coupe=None):
    """Produit les n images d'un plan. alt = variante de l'image qui apparaît au moment « bascule » (0 à 1)."""
    r = np.random.default_rng(graine); g = graine % 97; tb = int(n * bascule); fl = flux(im.bgr, alt.bgr) if alt is not None and geste else None; D = min(16, max(n - tb - 2, 2))
    for i in range(n):
        t, u = i / FPS, i / max(n - 1, 1); src = im.bgr; lum = 1.0; prof = im
        if alt is not None:
            if geste:
                k = adoucir((i - tb) / D); src = im.bgr if k <= 0 else alt.bgr if k >= 1 else melange(im.bgr, alt.bgr, float(k), fl)
            else:  # la lumière lâche, et quelque chose est là
                q = i - tb
                if q >= 0: src = alt.bgr if q not in (3, 4) else im.bgr
                if -7 <= q < 9: lum = (.55, .9, .12, .5, .05, .02, .02, 1.25, 1.1, .9, .04, .04, .95, .35, 1.05, 1.0)[q + 7]
        if "neon" in fx: v = np.sin(t * 13 + g) + np.sin(t * 31.7 + g * 2) + np.sin(t * 5.3); lum *= .45 if v > 1.7 else .8 if v > 1.25 else 1.08
        if alt is not None and not geste and src is alt.bgr: prof = alt
        m2, u2, z2 = mv, u, 1.0
        if coupe:  # plan long : on recadre plus serré à la fin d'une phrase, dans un autre mouvement
            if i < coupe: u2 = i / max(coupe - 1, 1)
            else: u2 = (i - coupe) / max(n - coupe - 1, 1); z2 = 1.34; m2 = {"avance": "droite", "recule": "avance", "gauche": "avance", "droite": "avance"}.get(mv, "avance")
        o, d = camera(prof, src, m2, u2, t, g, fx, foyer, z2); M = atm.vig * lum
        if "lampe" in fx:  # faisceau d'une lampe torche qui cherche
            lx = L * (foyer[0] + .20 * bruit1(t, g, .9) * (1 - .6 * u)); ly = H * (foyer[1] + .10 * bruit1(t, g + 5, 1.1)); q = np.sqrt((atm.x - lx) ** 2 + ((atm.y - ly) * .92) ** 2) / (L * .47)
            M = M * (.24 + 1.18 * np.clip(1.25 - q, 0, 1) ** .8 + .20 * np.exp(-(q * 2.4) ** 2))
        if "eclair" in fx: e = np.exp(-((t - .35) * 14) ** 2) + .7 * np.exp(-((t - .55) * 18) ** 2); M = M * (.62 + 1.35 * e)
        if "sombre" in fx: M = M * (1 - .30 * adoucir(u * 1.2))
        if "gyro" in fx:
            k = .5 + .5 * np.sin(t * 9); C = np.stack([1 + .75 * (1 - k) * (1 - atm.x / L), np.full_like(M, .86), 1 + .85 * k * (atm.x / L)], -1) * M[..., None]
        else: C = np.repeat(M[..., None], 3, 2)
        if "choc" in fx and i < 3: C = C * (2.1 - .45 * i)
        b = atm.brume(t + t_abs, cv2.resize(d, (L // 4, H // 4)), .20 if "brume" in fx else .065) * np.clip(M, 0, 1.2)
        o = cv2.multiply(o, np.clip(cv2.resize(C, (L, H), interpolation=cv2.INTER_LINEAR) * 64, 0, 255).astype(np.uint8), scale=1 / 64)
        b = cv2.resize((np.clip(b, 0, 1) * 255).astype(np.uint8), (L, H)); o = cv2.add(o, cv2.merge([b, (b * .93).astype(np.uint8), (b * .82).astype(np.uint8)]))
        poussiere(o, atm, t + t_abs, .75 * lum)
        if "video" in fx: o = surveillance(o, t_abs, t, texte, r)
        else: o = cv2.LUT(o, atm.lut)
        if "choc" in fx and t < .5: s = int(16 * np.exp(-t * 7)); o[..., 2] = np.roll(o[..., 2], s, 1); o[..., 0] = np.roll(o[..., 0], -s, 1)
        G = atm.grain[int(r.integers(5))]; y, x = r.integers(0, 60, 2); G = cv2.resize(G[y:y + H // 2, x:x + L // 2], (L, H), interpolation=cv2.INTER_LINEAR); o = cv2.addWeighted(o, 1, cv2.merge([G, G, G]), .9, -115.2)
        if debut_noir and i < 8: o = (o * (i / 8)).astype(np.uint8)
        yield o
