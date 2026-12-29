"""Donne vie à une illustration : caméra tenue à la main, lumière, brume, poussière, apparitions, image de caméra de surveillance."""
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
    """Illustration mise à la taille de travail, un peu plus grande que l'écran pour que la caméra puisse bouger."""

    def __init__(self, bgr):
        h, l = bgr.shape[:2]; self.l, self.h = int(L * MARGE), int(H * MARGE); k = max(self.l / l, self.h / h)
        g = cv2.resize(bgr, (int(np.ceil(l * k)), int(np.ceil(h * k))), interpolation=cv2.INTER_LANCZOS4 if k > 1 else cv2.INTER_AREA); x, y = (g.shape[1] - self.l) // 2, (g.shape[0] - self.h) // 2
        g = g[y:y + self.h, x:x + self.l]; n = .55 if k > 1.02 else .2; self.bgr = cv2.addWeighted(g, 1 + n, cv2.GaussianBlur(g, (0, 0), 1.6), -n, 0)


MOUV = {  # zoom début, zoom fin, décalage x début -> fin, y début -> fin (image rigide : rien ne se déforme jamais)
    "avance": (1.02, 1.16, 0, 0, 0, 0), "recule": (1.17, 1.02, 0, 0, 0, 0), "gauche": (1.10, 1.14, 62, -62, 0, 0), "droite": (1.10, 1.14, -62, 62, 0, 0),
    "haut": (1.10, 1.14, 0, 0, 90, -70), "bas": (1.10, 1.14, 0, 0, -70, 90), "fixe": (1.03, 1.05, 5, -5, 0, 0), "vite": (1.02, 1.34, 0, 0, 0, 0),
}


def camera(bgr, mv, u, t, g, fx, foyer, serre=1.0, tension=0.):
    """Caméra tenue à la main : uniquement zoom, déplacement et légère inclinaison de l'image entière."""
    z0, z1, x0, x1, y0, y1 = MOUV[mv]; e = .35 * adoucir(u) + .65 * u if mv != "vite" else adoucir(min(u * 1.6, 1)) ** .7
    z = (z0 + (z1 - z0) * e) * serre; m = 1 + 1.6 * tension; v = 1 + .7 * tension
    if "tremble" in fx: m, v = m + 1.6, 3.6
    dx = -(x0 + (x1 - x0) * e) + bruit1(t, g, v) * 7 * m + bruit1(t, g + 9, .6) * 8; dy = -(y0 + (y1 - y0) * e) + bruit1(t, g + 40, v * 1.1) * 8 * m; r = .55 * bruit1(t, g + 3, .5) * (1 + tension)
    dy += (serre - 1) * H * .30 if serre > 1.1 else 0  # recadrage serré : on garde les visages, souvent en haut
    if "choc" in fx: k = np.exp(-t * 5.5); dx += 42 * k * np.sin(t * 71 + g); dy += 36 * k * np.sin(t * 83); z *= 1 + .16 * (1 - np.exp(-t * 9))
    if "souffle" in fx: z *= 1 + .008 * np.sin(t * 2.4)
    cx, cy = (foyer[0] - .5) * L * .6, (foyer[1] - .5) * H * .6; hx = (z * bgr.shape[1] - L) / 2 - 14; hy = (z * bgr.shape[0] - H) / 2 - 10  # jamais de bord visible
    tx = float(np.clip(dx + cx * (1 - z), -hx, hx)); ty = float(np.clip(dy + cy * (1 - z), -hy, hy)); M = cv2.getRotationMatrix2D((bgr.shape[1] / 2, bgr.shape[0] / 2), float(np.clip(r, -.6, .6)), float(z))
    M[0, 2] += L / 2 - bgr.shape[1] / 2 + tx; M[1, 2] += H / 2 - bgr.shape[0] / 2 + ty
    return cv2.warpAffine(bgr, M, (L, H), flags=cv2.INTER_CUBIC, borderMode=cv2.BORDER_REPLICATE)


class Atmosphere:
    """Couches communes à toute la vidéo : brume, poussière, grain, vignette."""

    def __init__(self, graine):
        r = np.random.default_rng(graine); self.n1, self.n2 = nuage(H // 4, L // 2, graine), nuage(H // 4, L // 2, graine + 1, 9)
        self.grain = [np.clip(cv2.GaussianBlur(r.normal(0, 1, (H // 2 + 64, L // 2 + 64)).astype(np.float32), (0, 0), .7) * 11 + 128, 0, 255).astype(np.uint8) for _ in range(5)]
        y, x = np.mgrid[0:H // 4, 0:L // 4].astype(np.float32); q = ((x / (L / 4) - .5) / .74) ** 2 + ((y / (H / 4) - .47) / .70) ** 2; self.vig = np.clip(1.08 - .70 * q ** 1.3, .22, 1).astype(np.float32)
        self.x, self.y = x * 4, y * 4; self.p = r.random((70, 5)); self.r = r
        t = np.arange(256) / 255; c = np.clip(t ** .81 * 1.05, 0, 1); c = c * c * (3 - 2 * c) * .35 + c * .65  # contraste, noirs profonds légèrement bleutés
        self.lut = np.stack([np.clip(c * .97 + .020 * (1 - c), 0, 1), np.clip(c * .975 + .006 * (1 - c), 0, 1), np.clip(c * 1.02, 0, 1)], -1)[None] * 255
        self.lut = self.lut.astype(np.uint8)

    def brume(self, t, force):
        l = L // 4; a = int(t * 9) % l; b = int(t * 15 + 70) % l
        n = self.n1[:, a:a + l] * .6 + self.n2[:, l - b:2 * l - b] * .4 if b else self.n1[:, a:a + l]
        return np.clip(n - .42, 0, 1) * 1.3 * force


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
    b = int((t * 60) % (H // 5 + 60)) - 40; g[max(b, 0):max(b + 34, 0)] = np.clip(g[max(b, 0):max(b + 34, 0)].astype(np.int16) + 16, 0, 255)
    g = cv2.resize(g, (L, H), interpolation=cv2.INTER_LINEAR); g[::4] = (g[::4] * .72).astype(np.uint8); o = cv2.merge([(g * .86).astype(np.uint8), g, (g * .84).astype(np.uint8)])
    for (x, y, s) in ((70, 250, f"CAM 02  {texte}"), (70, 320, "02:%02d:%02d" % (13 + int(t) // 60, (41 + int(t)) % 60))): cv2.putText(o, s, (x, y), cv2.FONT_HERSHEY_DUPLEX, 1.5, (225, 240, 225), 3, cv2.LINE_AA)
    if int(t * 2) % 2 == 0: cv2.circle(o, (L - 110, 238), 17, (40, 40, 235), -1, cv2.LINE_AA)
    return o


def plan(im, n, mv, fx, graine, atm, alt=None, bascule=.5, foyer=(.5, .45), texte="CUISINE", t_abs=0., coupe=None, tension=(0., 0.), battements=(), spectre=None):
    """Produit les n images d'un plan. alt = variante qui apparaît au moment « bascule » (0 à 1), quand la lumière lâche."""
    r = np.random.default_rng(graine); g = graine % 97; tb = int(n * bascule)
    for i in range(n):
        t, u = i / FPS, i / max(n - 1, 1); src = im.bgr; lum = 1.0; k = tension[0] + (tension[1] - tension[0]) * u
        if alt is not None:
            q = i - tb
            if q >= 0: src = alt.bgr if q not in (3, 4) else im.bgr
            if -7 <= q < 9: lum = (.55, .9, .12, .5, .05, .02, .02, 1.25, 1.1, .9, .04, .04, .95, .35, 1.05, 1.0)[q + 7]
        if "apercu" in fx and spectre is not None and 0 <= i - int(n * .58) < 5: src = spectre.bgr; lum = (.75, .85, .6, .3, .08)[i - int(n * .58)]  # le visage passe, trop vite pour être sûr de l'avoir vu
        if "neon" in fx: v = np.sin(t * 13 + g) + np.sin(t * 31.7 + g * 2) + np.sin(t * 5.3); lum *= .45 if v > 1.7 else .8 if v > 1.25 else 1.08
        m2, u2, z2 = mv, u, 1.0
        if coupe:  # plan long : on recadre plus serré à la fin d'une phrase, dans un autre mouvement
            if i < coupe: u2 = i / max(coupe - 1, 1)
            else: u2 = (i - coupe) / max(n - coupe - 1, 1); z2 = 1.30; m2 = {"avance": "droite"}.get(mv, "avance")
        T = t + t_abs; b = [T - x for x in battements if 0 <= T - x < .5]; pouls = float(np.exp(-b[-1] * 9) * min(b[-1] / .03, 1)) * k if b else 0.  # l'image respire au rythme du cœur
        o = camera(src, m2, u2, t, g, fx, foyer, z2 * (1 + .012 * pouls), k); M = np.clip(atm.vig * lum, 0, 2) ** (1 + .55 * k + .5 * pouls)
        if "lampe" in fx:  # faisceau d'une lampe torche qui cherche, de plus en plus nerveux
            lx = L * (foyer[0] + .20 * bruit1(t, g, .9 + k) * (1 - .6 * u)); ly = H * (foyer[1] + .10 * bruit1(t, g + 5, 1.1 + k)); q = np.sqrt((atm.x - lx) ** 2 + ((atm.y - ly) * .92) ** 2) / (L * .47)
            M = M * (.24 + 1.18 * np.clip(1.25 - q, 0, 1) ** .8 + .20 * np.exp(-(q * 2.4) ** 2))
        if "eclair" in fx: e = np.exp(-((t - .35) * 14) ** 2) + .7 * np.exp(-((t - .55) * 18) ** 2); M = M * (.62 + 1.35 * e)
        if "sombre" in fx: M = M * (1 - .30 * adoucir(u * 1.2))
        if "gyro" in fx: c = .5 + .5 * np.sin(t * 9); C = np.stack([1 + .75 * (1 - c) * (1 - atm.x / L), np.full_like(M, .86), 1 + .85 * c * (atm.x / L)], -1) * M[..., None]
        else: C = np.repeat(M[..., None], 3, 2)
        if "choc" in fx and i < 3: C = C * (2.1 - .45 * i)
        b = atm.brume(T, .20 if "brume" in fx else .065) * np.clip(M, 0, 1.2)
        o = cv2.multiply(o, np.clip(cv2.resize(C.astype(np.float32), (L, H), interpolation=cv2.INTER_LINEAR) * 64, 0, 255).astype(np.uint8), scale=1 / 64)
        b = cv2.resize((np.clip(b, 0, 1) * 255).astype(np.uint8), (L, H)); o = cv2.add(o, cv2.merge([b, (b * .93).astype(np.uint8), (b * .82).astype(np.uint8)])); poussiere(o, atm, T, .75 * lum)
        o = surveillance(o, t_abs, t, texte, r) if "video" in fx else cv2.LUT(o, atm.lut)
        G = atm.grain[int(r.integers(5))]; y, x = r.integers(0, 60, 2); G = cv2.resize(G[y:y + H // 2, x:x + L // 2], (L, H), interpolation=cv2.INTER_LINEAR); yield cv2.addWeighted(o, 1, cv2.merge([G, G, G]), .9, -115.2)
