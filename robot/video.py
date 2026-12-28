"""Montage : histoire -> voix -> plans 3D -> sous-titres animés -> MP4 vertical 1080x1920."""
import re
import subprocess
import wave
import zlib
from pathlib import Path

import numpy as np

from . import histoire as H
from .son import SR, mixer
from .synchro import caler
from .voix import nue

RACINE = Path(__file__).resolve().parent.parent
FPS = 24
LARG, HAUT = 1080, 1920
MONSTRES = H.MONSTRES


def compiler():
    src, exe = RACINE / "moteur/moteur.c", RACINE / "moteur/moteur"
    if not exe.exists() or exe.stat().st_mtime < src.stat().st_mtime:
        subprocess.run(["gcc", "-O3", "-march=native", "-ffast-math", "-fopenmp", str(src), "-o", str(exe), "-lm"], check=True)
    return exe


def chronologie(h, voix, mini):
    """Place les phrases dans le temps et garantit la durée minimale."""
    sons = voix.lire([p["phrase"] for p in h["plans"]])
    avant = [.32 if "choc" in p["effets"] else .06 for p in h["plans"]]
    apres = [.95 if "choc" in p["effets"] else .16 for p in h["plans"]]
    apres[-1] = 2.2
    total = sum(len(s) / SR for s in sons) + sum(avant) + sum(apres)
    manque = max(0, mini - total)
    if manque:  # petites respirations réparties entre les phrases
        for i in range(len(apres)):
            apres[i] += manque / len(apres)
    t, plans, pistes = 0., [], []
    precedent = None
    for i, (p, s) in enumerate(zip(h["plans"], sons)):
        choc = "choc" in p["effets"]
        d = avant[i] + len(s) / SR + apres[i]
        if i == len(h["plans"]) - 1:
            d = np.ceil((t + d) * FPS) / FPS - t
        # le plan "choc" frappe d'abord, la voix suit
        debut_voix = t + (.75 if choc else avant[i])
        if choc:
            d += .43
        pistes.append((debut_voix, s))
        plans.append(dict(p, debut=t, duree=d, nouveau=p["decor"] != precedent, premier=True, voix=(debut_voix, len(s) / SR)))
        precedent = p["decor"]
        t += d
    return plans, pistes, t


def decouper(plans, rng):
    """Montage dynamique : un plan de plus de 4,4 s est coupé en deux angles."""
    out = []
    for p in plans:
        fixe = ({"choc", "porte", "apparait", "noir", "eclair", "chaise", "visage", "lit", "leve"} & set(p["effets"])) or any(a[1] in ("levite", "mur") for a in p["acteurs"])
        if p["duree"] > 4.4 and not fixe:
            humain = [a for a in p["acteurs"] if a[0] not in MONSTRES]
            choix = ["contre", "plongee", "travelling", "orbite", "recule"] + (["gros"] * 4 if humain and p["acteurs"][0][0] not in MONSTRES and p["acteurs"][0][1] not in ("dos", "marche") else [])
            if any(a[0] in MONSTRES for a in p["acteurs"]):
                choix += ["monstre"] * 3
            if p["decor"] in H.OBJETS:
                choix = ["contre", "orbite", "recule"]
            choix = [c for c in choix if c != p["cam"]]
            k = p["duree"] * .54
            out.append(dict(p, duree=k))
            out.append(dict(p, debut=p["debut"] + k, duree=p["duree"] - k, cam=str(rng.choice(choix)), nouveau=False, premier=False,
                            effets=[e for e in p["effets"] if e in H.FX_IMAGE]))
        else:
            out.append(p)
    return out


def ecrire_plans(plans, total, graine, chemin):
    lignes, fait, reste = [], 0, int(round(total * FPS))
    for i, p in enumerate(plans):
        fin = reste if i == len(plans) - 1 else int(round((p["debut"] + p["duree"]) * FPS))
        n = max(fin - fait, 1); fait += n
        objet = p["decor"] in H.OBJETS
        fx = sum(H.FX_IMAGE.get(e, 0) for e in set(p["effets"]))
        if i == len(plans) - 1:
            fx |= 4096
        act = " ".join(f"{H.PERSOS.index(a)} {H.POSES.index(b)} {H.PLACES.index(c)}" for a, b, c in p["acteurs"])
        lignes.append(f"{n} {11 if objet else H.NUM.get(p['decor'], H.DECORS.index(p['decor']))} {H.CAMERAS.index(p['cam'])} {H.OBJETS.index(p['decor']) if objet else int(p['decor'] == 'clinique')} "
                      f"{(graine + i * 7) % 100000} {fx} {len(p['acteurs'])} {act}")
    Path(chemin).write_text("\n".join(lignes) + "\n")
    return fait


# ---------- sous-titres ----------
def hms(t):
    c = int(round(max(t, 0) * 100))
    return f"{c // 360000}:{c // 6000 % 60:02d}:{c // 100 % 60:02d}.{c % 100:02d}"


def propre(s):
    return nue(s).replace("{", "(").replace("}", ")").replace("\\", "")


def sous_titres(h, plans, calage, total, chemin):
    L = ["[Script Info]", "ScriptType: v4.00+", f"PlayResX: {LARG}", f"PlayResY: {HAUT}", "WrapStyle: 0", "ScaledBorderAndShadow: yes", "", "[V4+ Styles]",
         "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding",
         "Style: Mot,Anton,104,&H00FFFFFF,&H00FFFFFF,&H00080808,&H96000000,0,0,0,0,100,100,1,0,1,8,4,5,90,90,0,1",
         "Style: Titre,Anton,92,&H00FFFFFF,&H00FFFFFF,&H001414B4,&H00000000,0,0,0,0,100,100,1,0,3,20,0,5,110,110,0,1",
         "Style: Vrai,Anton,54,&H0028D7FF,&H0028D7FF,&H00080808,&H96000000,0,0,0,0,100,100,2,0,1,6,2,5,90,90,0,1", "", "[Events]",
         "Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text",
         f"Dialogue: 1,{hms(0)},{hms(2.6)},Titre,,0,0,0,,{{\\pos(540,400)\\fad(0,250)\\fscx70\\fscy70\\t(0,140,\\fscx100\\fscy100)}}{propre(h['titre']).upper()}",
         f"Dialogue: 2,{hms(0)},{hms(2.6)},Vrai,,0,0,0,,{{\\pos(540,285)\\fad(0,250)}}HISTOIRE VRAIE{' • ' + propre(h['annee']) if h.get('annee') else ''}"]
    AV = .05  # le mot s'allume juste avant d'être prononcé, comme l'œil l'attend
    for n, (p, cal) in enumerate(zip(plans, calage)):
        mots = [propre(m) for m, _, _ in cal]; debs = [max(a - AV, 0) for _, a, _ in cal]; fins = [f for _, _, f in cal]
        suite = calage[n + 1][0][1] - AV if n + 1 < len(calage) else total
        groupes, g = [], []
        for i, m in enumerate(mots):
            if g and (len(g) >= 3 or sum(len(mots[j]) + 1 for j in g) + len(m) > 17 or debs[i] - fins[i - 1] > .30):
                groupes.append(g); g = []
            g.append(i)
            if m[-1:] in ".!?…,;:": groupes.append(g); g = []
        if g: groupes.append(g)
        choc = "choc" in p["effets"]; coul = "&H2020E0&" if choc or "grave" in p["effets"] else "&H28D7FF&"
        for k, g in enumerate(groupes):
            apres = debs[groupes[k + 1][0]] if k + 1 < len(groupes) else suite
            fin_g = apres if apres - fins[g[-1]] < .35 else fins[g[-1]] + .22
            for q, i in enumerate(g):
                fin = debs[g[q + 1]] if q + 1 < len(g) else fin_g
                if hms(debs[i]) == hms(fin): continue
                pop = "\\fscx84\\fscy84\\t(0,80,\\fscx100\\fscy100)" if q == 0 else ""
                txt = " ".join((f"{{\\c{coul}}}{mots[j].upper()}{{\\c&HFFFFFF&}}" if j == i else mots[j].upper()) for j in g)
                L.append(f"Dialogue: 0,{hms(debs[i])},{hms(fin)},Mot,,0,0,0,,{{\\pos(540,1290){pop}}}{txt}")
    Path(chemin).write_text("\n".join(L) + "\n", encoding="utf-8")


def fabriquer(h, voix, sortie, cfg):
    sortie = Path(sortie); sortie.parent.mkdir(parents=True, exist_ok=True); tmp = sortie.parent / ("_" + sortie.stem); tmp.mkdir(exist_ok=True)
    graine = zlib.crc32(h["nom"].encode()) % 90000; rng = np.random.default_rng(graine)
    phrases, pistes, total = chronologie(h, voix, float(cfg.get("duree_min", 63)))
    plans = decouper(phrases, rng); n = ecrire_plans(plans, total, graine, tmp / "plans.txt"); total = n / FPS
    print(f"« {h['titre']} » : {total:.1f} s, {len(plans)} plans, {n} images", flush=True)
    son = mixer(total, pistes, plans, graine)
    with wave.open(str(tmp / "son.wav"), "wb") as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes((np.clip(son.T, -1, 1) * 32000).astype("<i2").tobytes())
    sous_titres(h, phrases, caler(pistes, [p["phrase"] for p in phrases], total), total, tmp / "titres.ass")
    lw = int(cfg.get("largeur_3d", 720)) // 8 * 8; lh = lw * 16 // 9
    # un seul encodage : images 3D + agrandissement + sous-titres + son
    filtre = f"scale={LARG}:{HAUT}:flags=lanczos,unsharp=5:5:0.6,ass=titres.ass:fontsdir={RACINE / 'polices'},format=yuv420p"
    prov = tmp / "video.mp4"
    debit = int(min(8000, 85e6 * 8 / 1000 / total - 160))  # Buffer accepte 100 Mo au maximum par envoi
    ff = ["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{lw}x{lh}", "-r", str(FPS), "-i", "-", "-i", "son.wav",
          "-map", "0:v", "-map", "1:a", "-vf", filtre, "-c:v", "libx264", "-preset", "veryfast", "-crf", "21", "-maxrate", f"{debit}k", "-bufsize", f"{debit * 3 // 2}k",
          "-af", "loudnorm=I=-14:TP=-1.5:LRA=11", "-ar", str(SR), "-c:a", "aac", "-b:a", "160k", "-movflags", "+faststart", "-shortest", "video.mp4"]
    moteur = subprocess.Popen([str(compiler()), str(lw), str(lh), str(FPS), str(tmp / "plans.txt")], stdout=subprocess.PIPE)
    enc = subprocess.run(ff, stdin=moteur.stdout, cwd=tmp); moteur.stdout.close(); code = moteur.wait()
    if enc.returncode or code:
        raise RuntimeError(f"rendu interrompu (moteur {code}, ffmpeg {enc.returncode})")
    prov.replace(sortie)
    return sortie, total
