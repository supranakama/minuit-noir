"""Dossier de contrôle d'une vidéo (branche rendu-eNNN) : images, voix, planches à regarder, numéro du post Buffer."""
import json
from pathlib import Path

import cv2
import numpy as np

from .illustre import empreinte, lots


def planche(L, chemin, l=230, col=9):
    h = l * 16 // 9; T = []
    for nom, im in L: i = cv2.resize(im, (l, h), interpolation=cv2.INTER_AREA); cv2.rectangle(i, (0, 0), (62, 28), (0, 0, 0), -1); cv2.putText(i, nom, (4, 21), 0, .7, (80, 80, 255), 2); T.append(i)
    while len(T) % col: T.append(np.zeros((h, l, 3), np.uint8))
    cv2.imwrite(str(chemin), np.vstack([np.hstack(T[k:k + col]) for k in range(0, len(T), col)]), [1, 82])


def ecrire(h, images, video, x, entendus, dossier, **info):
    images, d = Path(images), Path(dossier); d.mkdir(parents=True, exist_ok=True); L = []
    for nom, p, r in sorted((x_ for g in lots(h) for x_ in g)): im = cv2.imread(str(images / f"{nom}.png")); cv2.imwrite(str(d / f"{nom}.jpg"), im, [1, 94]); L.append((nom, im)); hd = images / f"{nom}_hd.jpg"; (d / hd.name).unlink(missing_ok=True); hd.exists() and (d / hd.name).write_bytes(hd.read_bytes()); info.setdefault("images", {})[nom] = empreinte(p, r)
    planche(L, d / "planche-images.jpg"); c = cv2.VideoCapture(str(video)); fps = c.get(5) or 30; n = int(c.get(7)); V = []
    for t in np.arange(.6, n / fps - .1, 2.2): c.set(1, int(t * fps)); ok, f = c.read(); V += [(f"{t:.0f}s", f)] if ok else []
    c.set(1, max(n - 8, 0)); ok, f = c.read(); V += [("fin", f)] if ok else []
    for q, u in enumerate((.2, .5, .8), 1):  # trois vues en taille réelle, pour juger la netteté
        c.set(1, int(n * u)); ok, f = c.read(); ok and cv2.imwrite(str(d / f"vue-{q}.jpg"), f, [1, 95])
    c.set(1, 6); ok, f = c.read(); ok and cv2.imwrite(str(d / "miniature.jpg"), f, [1, 95])  # telle que TikTok la prendra
    planche(V, d / "planche-video.jpg", 200, 11); np.savez_compressed(d / "voix.npz", x=(x * 32000).astype(np.int16)); (d / "mots.json").write_text(json.dumps([(float(a), float(b), m) for a, b, m in entendus], ensure_ascii=False))
    info["texte"] = " ".join(p["dit"] for p in h["plans"]); info["duree"] = round(n / fps, 1); (d / "info.json").write_text(json.dumps(info, ensure_ascii=False, indent=1), encoding="utf-8")


def voix(h, dossier):
    """Reprend la voix déjà enregistrée si le texte est le même."""
    d = Path(dossier)
    if not (d / "info.json").exists() or json.loads((d / "info.json").read_text(encoding="utf-8")).get("texte") != " ".join(p["dit"] for p in h["plans"]): return None
    return np.load(d / "voix.npz")["x"].astype(np.float32) / 32000, [tuple(m) for m in json.loads((d / "mots.json").read_text())]
