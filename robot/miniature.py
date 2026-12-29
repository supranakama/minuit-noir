"""Miniature de la vidéo : le visage de l'accroche, un titre énorme, lisible même en tout petit sur le profil TikTok."""
from pathlib import Path

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

L, H, IMAGES, INSTANT = 1080, 1920, 12, 200  # la miniature occupe les 12 premières images (0,4 s) ; TikTok la prend à 200 ms
POLICE = next(p for p in sorted((Path(__file__).resolve().parent.parent / "polices").iterdir()) if p.name.lower().startswith("anton") and p.suffix.lower() in (".ttf", ".otf"))


def couper(mots, n):
    """Répartit les mots sur n lignes les plus égales possible."""
    if n == 1: return [" ".join(mots)]
    return min(([" ".join(mots[:k])] + couper(mots[k:], n - 1) for k in range(1, len(mots) - n + 2)), key=lambda T: max(map(len, T)))


def visage(bgr):
    """Centre et taille du visage : la zone la plus éclairée vers le milieu de l'image (le visage est toujours ce que la lumière montre)."""
    h, l = bgr.shape[:2]
    v = cv2.GaussianBlur(cv2.cvtColor(bgr, cv2.COLOR_BGR2GRAY).astype(np.float32), (0, 0), l * .09); Y, X = np.mgrid[0:h, 0:l].astype(np.float32); v *= np.exp(-((X / l - .5) / .22) ** 2 - ((Y / h - .38) / .22) ** 2); y, x = np.unravel_index(int(v.argmax()), v.shape); return float(x), float(y), l * .50


def composer(h, bgr):
    hb, lb = bgr.shape[:2]; k = max(L / lb, H / hb); x, y, c = visage(bgr); z = k * float(np.clip(620 / (c * k), 1.02, 1.55))  # le visage occupe toujours le haut de la miniature
    tx, ty = L / 2 - x * z, 545 - y * z; tx = float(np.clip(tx, L - lb * z, 0)); ty = min(ty, 0.)  # en bas, le vide est caché par le fondu au noir
    g = cv2.warpAffine(bgr, np.float32([[z, 0, tx], [0, z, ty]]), (L, H), flags=cv2.INTER_CUBIC).astype(np.float32) / 255
    g = np.clip(g ** .80 * 1.14, 0, 1); yy = np.linspace(0, 1, H, dtype=np.float32)[:, None, None]; g = g * (1 - .93 * np.clip((yy - .50) / .16, 0, 1))  # éclairci pour les petits écrans, fondu au noir sous le visage
    im = Image.fromarray((g[..., ::-1] * 255).astype(np.uint8)); d = ImageDraw.Draw(im); mots = h.get("miniature", h["accroche"]).upper().replace("?", "\u00a0?").replace(" \u00a0", "\u00a0").split(" ")
    meilleur = None
    for n in range(1, min(len(mots), 3) + 1):  # la disposition qui donne les plus grandes lettres, dans la zone visible sur le profil (format 3:4)
        T = couper(mots, n)
        for t in range(330, 60, -6):
            f = ImageFont.truetype(str(POLICE), t)
            if max(d.textlength(s, font=f) for s in T) <= 960 and n * t * 1.16 <= 520: break
        if not meilleur or t > meilleur[0]: meilleur = (t, T, f)
    t, T, f = meilleur; pas = t * 1.16; y = 1370 - len(T) * pas / 2
    for i, s in enumerate(T): d.text((L / 2, y + pas * (i + .5)), s, font=f, anchor="mm", fill=(226, 24, 28) if i == len(T) - 1 else (246, 243, 236), stroke_width=max(t // 22, 5), stroke_fill=(0, 0, 0))
    p = ImageFont.truetype(str(POLICE), 44); s = "INSPIRÉ DE FAITS RÉELS"; w = d.textlength(s, font=p) / 2 + 26; yb = y - 50; d.rectangle((L / 2 - w, yb - 36, L / 2 + w, yb + 36), fill=(176, 22, 26)); d.text((L / 2, yb), s, font=p, anchor="mm", fill="white")
    return cv2.cvtColor(np.asarray(im), cv2.COLOR_RGB2BGR)


def animer(m):
    """Les premières images de la vidéo : la miniature surgit (éclair, léger zoom), puis l'histoire enchaîne."""
    for i in range(IMAGES):
        z = 1.05 - .05 * min(i / 4, 1); M = cv2.getRotationMatrix2D((L / 2, H / 2), 0, z); o = cv2.warpAffine(m, M, (L, H), flags=cv2.INTER_CUBIC, borderMode=cv2.BORDER_REPLICATE)
        yield cv2.convertScaleAbs(o, alpha=(1.9, 1.5, 1.2)[i]) if i < 3 else o
