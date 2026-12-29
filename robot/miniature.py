"""Miniature de la vidéo : même modèle partout, mais une couleur et un cadrage par vidéo ; le visage de l'accroche, un titre énorme, lisible même en tout petit sur le profil TikTok."""
from pathlib import Path

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

L, H, IMAGES, INSTANT = 1080, 1920, 12, 200  # la miniature occupe les 12 premières images (0,4 s) ; TikTok la prend à 200 ms
POLICE = next(p for p in sorted((Path(__file__).resolve().parent.parent / "polices").iterdir()) if p.name.lower().startswith("anton") and p.suffix.lower() in (".ttf", ".otf"))


# une ambiance par vidéo, dans l'ordre des numéros : (ombres, teintes moyennes, lumières, couleur du mot fort), en RVB ; 7 ambiances pour 3 vidéos par jour, donc jamais la même côte à côte ni en colonne
AMBIANCES = {
    "sang": ((74, 0, 6), (206, 20, 22), (255, 232, 214), (255, 214, 40)), "poison": ((4, 44, 14), (62, 158, 40), (240, 255, 206), (190, 255, 40)),
    "violet": ((36, 6, 72), (134, 48, 196), (252, 228, 255), (255, 92, 200)), "braise": ((78, 24, 0), (232, 104, 8), (255, 240, 200), (255, 196, 30)),
    "glace": ((2, 28, 74), (24, 116, 206), (228, 246, 255), (90, 220, 255)), "os": ((58, 50, 40), (166, 150, 124), (255, 250, 236), (226, 24, 28)),
    "marais": ((0, 42, 48), (14, 142, 138), (226, 255, 248), (255, 74, 40)),
}
CADRES = ((640, 0), (700, -5), (600, 4), (740, 0), (640, -4), (720, 3), (620, 0))  # taille du visage, inclinaison en degrés


def couper(mots, n):
    """Répartit les mots sur n lignes les plus égales possible."""
    if n == 1: return [" ".join(mots)]
    return min(([" ".join(mots[:k])] + couper(mots[k:], n - 1) for k in range(1, len(mots) - n + 2)), key=lambda T: max(map(len, T)))


def visage(bgr):
    """Centre et taille du visage : la zone la plus éclairée vers le milieu de l'image (le visage est toujours ce que la lumière montre)."""
    h, l = bgr.shape[:2]
    v = cv2.GaussianBlur(cv2.cvtColor(bgr, cv2.COLOR_BGR2GRAY).astype(np.float32), (0, 0), l * .09); Y, X = np.mgrid[0:h, 0:l].astype(np.float32); v *= np.exp(-((X / l - .5) / .22) ** 2 - ((Y / h - .38) / .22) ** 2); y, x = np.unravel_index(int(v.argmax()), v.shape); return float(x), float(y), l * .50


def teinter(g, A):
    """Affiche en deux tons : les ombres prennent la couleur de la vidéo au lieu du noir, le visage reste presque blanc."""
    v = np.clip(g @ np.float32([.114, .587, .299]), 0, 1); v = np.clip((v - .02) / (np.percentile(v[:1100], 99.3) - .02), 0, 1) ** .74
    o, m, c = (np.float32(k) / 255 for k in A[:3]); a = np.clip(v / .46, 0, 1)[..., None]; b = np.clip((v - .46) / .54, 0, 1)[..., None]; r = (o + (m - o) * a) * (1 - b) + c * b
    return (r * .86 + g[..., ::-1] * .14)[..., ::-1]


def composer(h, bgr, numero=0):
    noms = list(AMBIANCES); A = AMBIANCES.get(h.get("ambiance"), AMBIANCES[noms[numero % len(noms)]]); taille, angle = CADRES[numero % len(CADRES)]
    hb, lb = bgr.shape[:2]; k = max(L / lb, H / hb); x, y, c = visage(bgr); z = k * float(np.clip(taille / (c * k), 1.02 if not angle else 1.16, 1.75))  # le visage occupe toujours le haut de la miniature
    M = cv2.getRotationMatrix2D((x, y), angle, z); M[:, 2] += (L / 2 - x, 545 - y); q = np.float32([M @ (u, w, 1) for u, w in ((0, 0), (lb, 0), (0, hb), (lb, hb))]); M[0, 2] += min(0, -max(q[0][0], q[2][0])) + max(0, L - min(q[1][0], q[3][0])); M[1, 2] += min(0, -max(q[0][1], q[1][1]))
    g = np.clip(cv2.warpAffine(bgr, M, (L, H), flags=cv2.INTER_CUBIC, borderMode=cv2.BORDER_REPLICATE).astype(np.float32) / 255, 0, 1); g = teinter(g, A)
    yy = np.linspace(0, 1, H, dtype=np.float32)[:, None, None]; f = np.clip((yy - .50) / .17, 0, 1); fond = np.float32(A[0])[::-1] / 255 * .55; g = np.clip(g * (1 - f) + fond * f, 0, 1)
    im = Image.fromarray((g[..., ::-1] * 255).astype(np.uint8)); d = ImageDraw.Draw(im); mots = h.get("miniature", h["accroche"]).upper().replace("?", "\u00a0?").replace(" \u00a0", "\u00a0").split(" ")
    meilleur = None
    for n in range(1, min(len(mots), 3) + 1):  # la disposition qui donne les plus grandes lettres, dans la zone visible sur le profil (format 3:4)
        T = couper(mots, n)
        for t in range(330, 60, -6):
            f = ImageFont.truetype(str(POLICE), t)
            if max(d.textlength(s, font=f) for s in T) <= 960 and n * t * 1.16 <= 520: break
        if not meilleur or t > meilleur[0]: meilleur = (t, T, f)
    t, T, f = meilleur; pas = t * 1.16; y = 1370 - len(T) * pas / 2
    for i, s in enumerate(T): d.text((L / 2, y + pas * (i + .5)), s, font=f, anchor="mm", fill=A[3] if i == len(T) - 1 else (250, 248, 242), stroke_width=max(t // 22, 5), stroke_fill=(0, 0, 0))
    p = ImageFont.truetype(str(POLICE), 44); s = "INSPIRÉ DE FAITS RÉELS"; w = d.textlength(s, font=p) / 2 + 26; yb = y - 50; d.rectangle((L / 2 - w, yb - 36, L / 2 + w, yb + 36), fill=(12, 8, 10)); d.text((L / 2, yb), s, font=p, anchor="mm", fill="white")
    return cv2.cvtColor(np.asarray(im), cv2.COLOR_RGB2BGR)


def animer(m):
    """Les premières images de la vidéo : la miniature surgit (éclair, léger zoom), puis l'histoire enchaîne."""
    for i in range(IMAGES):
        z = 1.05 - .05 * min(i / 4, 1); M = cv2.getRotationMatrix2D((L / 2, H / 2), 0, z); o = cv2.warpAffine(m, M, (L, H), flags=cv2.INTER_CUBIC, borderMode=cv2.BORDER_REPLICATE)
        yield cv2.convertScaleAbs(o, alpha=(1.9, 1.5, 1.2)[i]) if i < 3 else o
