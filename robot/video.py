"""Montage : illustrations animées + voix en une prise + sous-titres mot à mot -> MP4 vertical 1080x1920."""
import json
import re
import subprocess
import wave
import zlib
from pathlib import Path

import cv2
import numpy as np

from . import anime as A
from . import miniature as MI
from . import voix as VX
from .son import SR, battements, courbe, mixer

RACINE = Path(__file__).resolve().parent.parent
AVANT, APRES, VOIX_MAX = .15, .95, 57.5  # la vidéo entière dure moins de 59 secondes et se coupe net, pour repartir en boucle


def hms(t): c = int(round(max(t, 0) * 100)); return f"{c // 360000}:{c // 6000 % 60:02d}:{c // 100 % 60:02d}.{c % 100:02d}"


def sous_titres(h, plans, chemin):
    """Les mots apparaissent un à un, au moment où ils sont prononcés ; le groupe reste centré et ne bouge pas."""
    L = ["[Script Info]", "ScriptType: v4.00+", f"PlayResX: {A.L}", f"PlayResY: {A.H}", "WrapStyle: 0", "ScaledBorderAndShadow: yes", "", "[V4+ Styles]",
         "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding",
         "Style: Mot,Anton,104,&H00EAF2F5,&H00FFFFFF,&H00050505,&HA0000000,0,0,0,0,100,100,1.5,0,1,6,3,5,80,80,0,1", "Style: Acc,Anton,128,&H00EAF2F5,&H00FFFFFF,&H00050505,&HC0000000,0,0,0,0,100,100,2,0,1,7,5,5,70,70,0,1",
         "Style: Vrai,Anton,46,&H00FFFFFF,&H00FFFFFF,&H001A1AB0,&H00000000,0,0,0,0,100,100,4,0,3,14,0,5,80,80,0,1", "", "[Events]", "Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text"]
    L += [f"Dialogue: 2,{hms(MI.IMAGES / A.FPS)},{hms(2.2)},Vrai,,0,0,0,,{{\\pos(540,225)\\fad(0,200)}}INSPIRÉ DE FAITS RÉELS"]
    L.append(f"Dialogue: 2,{hms(plans[-1].get('t0', 0) + .3)},{hms(9999)},Vrai,,0,0,0,,{{\\pos(540,1465)\\fad(250,0)}}ABONNE-TOI  ·  3 HISTOIRES PAR JOUR")
    M = [(m.replace("{", "(").replace("}", ")"), a, b, i) for i, p in enumerate(plans) for m, a, b in p["mots"]]; G, g = [], []
    for k in range(1, len(M)):  # jamais deux mots au même instant, même quand la voix accélère
        if M[k][1] < M[k - 1][1] + .07: M[k] = (M[k][0], M[k - 1][1] + .07, max(M[k][2], M[k - 1][1] + .14), M[k][3])
    for k, w in enumerate(M):
        if g and (len(g) >= 4 or sum(len(M[j][0]) + 1 for j in g) + len(w[0]) > 17 or w[1] - M[k - 1][2] > .32 or w[3] != M[k - 1][3] and w[1] - M[k - 1][2] > .12): G.append(g); g = []
        g.append(k)
        if re.search(r"[.!?…:]$", w[0]) and not w[0].endswith("..."): G.append(g); g = []
    if g: G.append(g)
    for q, g in enumerate(G):
        fin = min(max(M[g[-1]][2] + .35, M[g[-1]][1] + .3), M[G[q + 1][0]][1] - .04 if q + 1 < len(G) else 1e9); rouge = "choc" in plans[M[g[0]][3]].get("sons", [])
        for k, i in enumerate(g):
            a = M[i][1] - .04; b = M[g[k + 1]][1] - .04 if k + 1 < len(g) else fin
            a = max(a, MI.IMAGES / A.FPS)  # rien par-dessus la miniature
            if b <= a or hms(a) == hms(b): continue
            t = " ".join(("" if j <= i else "{\\alpha&HFF&}") + ("{\\c&H2626D8&}" if rouge else "") + M[j][0].upper() for j in g); L.append(f"Dialogue: 0,{hms(a)},{hms(b)},Mot,,0,0,0,,{{\\pos(540,1330)}}{t}")
    Path(chemin).write_text("\n".join(L) + "\n", encoding="utf-8")


def recadrer(bgr, zoom, dy=0.):
    """Gros plan sur le visage de l'image d'accroche (dy > 0 : plus bas, vers la bouche)."""
    H_, L_ = bgr.shape[:2]; x, y, c = MI.visage(bgr); l, h = L_ / zoom, H_ / zoom; a = int(np.clip(x - l / 2, 0, L_ - l)); b = int(np.clip(y + dy * c - h / 2, 0, H_ - h)); return bgr[b:b + int(h), a:a + int(l)]


def monter(h, images, sortie, x, entendus):
    """x = voix traitée (44,1 kHz), entendus = [(début, fin, mot)]"""
    x, entendus = VX.resserrer(x, entendus); sortie = Path(sortie); images = Path(images).resolve(); tmp = sortie.parent / ("_" + sortie.stem); tmp.mkdir(parents=True, exist_ok=True); g = zlib.crc32(h["titre"].encode()) % 90000
    P = [dict(p) for p in h["plans"]]; cal = VX.caler(P, entendus, x); AV = AVANT; tot = AV + len(x) / SR + APRES; ids = {p["id"]: i for i, p in enumerate(P) if p.get("id")}
    for i, p in enumerate(P): p["mots"] = [(m, a + AV, b + AV) for m, a, b in cal[i]]; p["t0"] = 0. if i == 0 else p["mots"][0][1] - .10
    for i, p in enumerate(P): p["t1"] = P[i + 1]["t0"] if i + 1 < len(P) else tot
    n = [round(p["t0"] * A.FPS) for p in P] + [round(tot * A.FPS)]; 
    for p in P:  # « au » : l'apparition tombe exactement sur un mot prononcé
        if p.get("alt") and p.get("au"):
            q = next((a for m, a, _ in p["mots"] if VX.lettres(m) == VX.lettres(p["au"])), None)
            if q: p["bascule"] = min(max((q - p["t0"]) / (p["t1"] - p["t0"]), .1), .9)
    p = P[0]; p["coupes"] = []; q = 1.25  # accroche : une nouvelle image toutes les 1,3 s environ, sur le début d'un mot si possible, avec un coup sourd
    while q < p["t1"] - .75: m = min((a - .05 for _, a, _ in p["mots"]), key=lambda t: abs(t - q)); q = m if abs(m - q) < .3 else q; p["coupes"].append(q); q += 1.3
    quand = lambda p: p["t0"] + (p["t1"] - p["t0"]) * p.get("bascule", .5) if p.get("alt") else p["t0"]
    choc = next((quand(p) for p in P if "choc" in p.get("sons", [])), None); sil = [(max(p["t0"] - .1, quand(p) - 1.3), quand(p)) for p in P if "silence" in p.get("sons", [])]; coeur = battements(tot, choc, sil); son = mixer(tot, (AV, x), P, g, choc, coeur, sil)
    with wave.open(str(tmp / "son.wav"), "wb") as w: w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes((np.clip(son.T, -1, 1) * 32000).astype("<i2").tobytes())
    e = subprocess.run(["ffmpeg", "-hide_banner", "-i", str(tmp / "son.wav"), "-af", "ebur128", "-f", "null", "-"], capture_output=True, text=True).stderr; gain = -13.5 - float(re.findall(r"I:\s+(-?[\d.]+) LUFS", e)[-1])  # volume fixe : les silences restent des silences
    sous_titres(h, P, tmp / "t.ass"); atm = A.Atmosphere(g)
    print(f"« {h['titre']} » : {tot:.1f} s, {len(P)} plans, {n[-1]} images", flush=True)
    im = lambda k: A.Image(cv2.imread(str(next(q for q in (images / f"{k}_hd.jpg", images / f"{k}.png") if q.exists())))); deb = int(min(8000, 88e6 * 8 / 1000 / tot - 170))
    ff = subprocess.Popen(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "bgr24", "-s", f"{A.L}x{A.H}", "-r", str(A.FPS), "-i", "-", "-i", "son.wav", "-vf", f"ass=t.ass:fontsdir={RACINE / 'polices'},format=yuv420p",
                           "-c:v", "libx264", "-preset", "medium", "-crf", "18", "-x264-params", "aq-mode=3", "-maxrate", f"{deb}k", "-bufsize", f"{deb}k", "-af", f"volume={gain:.1f}dB,alimiter=limit=0.86:attack=4:release=60:level=disabled", "-ar", "44100", "-c:a", "aac", "-b:a", "160k", "-movflags", "+faststart", "-shortest", "v.mp4"], stdin=subprocess.PIPE, cwd=tmp)
    spectre = next((im(f"{i:02d}b") for i, p in enumerate(P) if p.get("alt") and "choc" in p.get("sons", [])), None)
    numero = re.match(r"e(\d+)", sortie.stem); vues = MI.animer(MI.composer(h, cv2.imread(str(next(q for q in (images / "00_hd.jpg", images / "00.png") if q.exists()))), int(numero[1]) if numero else 0))
    f0 = [0] + [round(q * A.FPS) for q in P[0]["coupes"]] + [n[1]]; brut = cv2.imread(str(next(q for q in (images / "00_hd.jpg", images / "00.png") if q.exists())))
    for j, (d, e) in enumerate(zip(f0, f0[1:])):
        for o in A.plan(A.Image(brut if not j else recadrer(brut, *((1.35, .16), (1.8, -.10), (1.15, 0.), (2.3, -.14))[j % 4])), e - d, ("vite" if j % 2 == 0 else "avance"), P[0].get("fx", []) + ([] if j else ["choc"]), g + j * 31, atm, None, .5, P[0].get("foyer", (.5, .45)), "CUISINE", d / A.FPS, None,
                        tuple(float(courbe(P[0][q], tot, choc)) for q in ("t0", "t1")), coeur): ff.stdin.write(next(vues, o).tobytes())
    for i, p in enumerate(P):
        if i == 0: continue
        k = f"{ids[p['base']] if p.get('base') else i:02d}"; b = im(f"{i:02d}b") if p.get("alt") else None
        c = None
        if not p.get("alt") and p.get("coupe", True) and "video" not in p.get("fx", []) and p["t1"] - p["t0"] > 3.0:  # coupe à la fin d'une phrase, vers le milieu
            Q = [b_ for (m, _, _), (_, b_, _) in zip(p["mots"], p["mots"][1:]) if m[-1:] in ".!?,…"]; Q = [q for q in Q if q - p["t0"] > 1.1 and p["t1"] - q > 1.1]
            if Q: c = round((min(Q, key=lambda q: abs(q - (p["t0"] + p["t1"]) / 2)) - .08) * A.FPS) - n[i]
        for o in A.plan(im(k), n[i + 1] - n[i], p.get("mv", "avance"), p.get("fx", []) + (["choc"] if {"choc", "frappe"} & set(p.get("sons", [])) and not b else []), g + i * 13, atm, b, p.get("bascule", .5), p.get("foyer", (.5, .45)),
                        p.get("cam", "CUISINE"), n[i] / A.FPS, c, tuple(float(courbe(p[q], tot, choc)) for q in ("t0", "t1")), coeur, spectre): ff.stdin.write(next(vues, o).tobytes())
    ff.stdin.close()
    if ff.wait(): raise RuntimeError("encodage interrompu")
    (tmp / "v.mp4").replace(sortie); return tot
