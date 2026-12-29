"""Dessine les illustrations d'une histoire avec FLUX.2 klein (libre, Apache 2.0), sans carte graphique, via stable-diffusion.cpp."""
import json
import subprocess
import time
import zlib
from pathlib import Path

STYLE = ("Terrifying dark painterly digital illustration for a high-end horror graphic novel, nightmarish and deeply unsettling, realistic proportions, one single harsh light source, most of the frame swallowed by pitch-black shadows, "
         "oppressive dread, cold sickly desaturated teal palette with rare amber light, decay and grime, highly detailed, vertical composition, no text, no letters, no signature, no logo, no watermark. ")
H = Path.home()


def prompt(h, s, style=True):
    for k, v in h.get("persos", {}).items(): s = s.replace("{" + k + "}", v)
    return (STYLE if style else "") + s


def lots(h):
    """[(nom du plan, [(fichier, consigne, image de départ)])] ; un plan qui repart d'une autre image reste dans le même lot qu'elle."""
    P = h["plans"]; ids = {p["id"]: i for i, p in enumerate(P) if p.get("id")}; groupes = {}
    for i, p in enumerate(P):
        r = i
        while P[r].get("base"): r = ids[P[r]["base"]]
        T = groupes.setdefault(r, [])
        if p.get("image"): T.append((f"{i:02d}", prompt(h, p["image"]), None))
        if p.get("alt"): T.append((f"{i:02d}b", prompt(h, p["alt"], bool(p.get("alt_neuf"))), None if p.get("alt_neuf") else f"{ids[p['base']] if p.get('base') else i:02d}"))
    return list(groupes.values())


def repartir(h, n):
    """Répartit le travail entre n machines (une modification coûte le double d'une image)."""
    B = [[] for _ in range(n)]; c = [0] * n
    for g in sorted(lots(h), key=lambda g: -sum(2 if x[2] else 1 for x in g)): k = c.index(min(c)); B[k] += g; c[k] += sum(2 if x[2] else 1 for x in g)
    return B


def dessiner(fichier, texte, sortie, graine, ref=None, essais=2):
    M = H / "modeles"
    for e in range(essais):
        c = [str(H / "sd/sd-cli"), "--diffusion-model", str(M / "klein.gguf"), "--vae", str(M / "vae.safetensors"), "--llm", str(M / "qwen.gguf"), "-p", texte, "--cfg-scale", "1.0", "--steps", "4",
             "--sampling-method", "euler", "-W", "576", "-H", "1024", "-s", str(graine + e), "-o", str(sortie / f"{fichier}.png"), "-t", "4", "--diffusion-fa"] + (["-r", str(sortie / f"{ref}.png")] if ref else [])
        t = time.time(); r = subprocess.run(c, capture_output=True, text=True)
        if r.returncode == 0 and (sortie / f"{fichier}.png").exists(): print(f"image {fichier} : {time.time() - t:.0f} s", flush=True); return
        print((r.stdout + r.stderr)[-1500:], flush=True)
    raise RuntimeError(f"image {fichier} impossible")


def empreinte(texte, ref=None): return f"{zlib.crc32((texte + '|' + (ref or '')).encode()):08x}"


def reprendre(rendu, nom, texte, sortie, ref=None):
    """Réutilise une image déjà dessinée et validée, si sa consigne n'a pas changé."""
    r = Path(rendu); f = r / f"{nom}.jpg"; i = r / "info.json"
    if not (f.exists() and i.exists()) or json.loads(i.read_text(encoding="utf-8")).get("images", {}).get(nom) != empreinte(texte, ref): return False
    import shutil
    if shutil.which("ffmpeg"): subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(f), str(sortie / f"{nom}.png")], check=True)
    else: from PIL import Image; Image.open(f).save(sortie / f"{nom}.png")
    print(f"image {nom} : déjà prête", flush=True); return True


def nettete(nom, sortie, rendu="rendu", reprise=False):
    """Version nette de l'image (agrandissement Real-ESRGAN, adouci avec le dessin d'origine). En cas d'échec, le dessin d'origine suffit."""
    import shutil
    f = Path(sortie) / f"{nom}_hd.jpg"; m = H / "nettete.pth"; tmp = Path(sortie) / f"{nom}_x4.tmp.png"
    if reprise and (Path(rendu) / f.name).exists(): shutil.copy(Path(rendu) / f.name, f); return True
    f.unlink(missing_ok=True)
    try:
        from PIL import Image
        t = time.time(); subprocess.run([str(H / "sd/sd-cli"), "-M", "upscale", "--upscale-model", str(m), "-i", str(Path(sortie) / f"{nom}.png"), "-o", str(tmp), "-t", "4"], capture_output=True, check=True, timeout=900)
        T = (1188, 2112); a = Image.open(tmp).convert("RGB").resize(T, Image.LANCZOS); b = Image.open(Path(sortie) / f"{nom}.png").convert("RGB").resize(T, Image.LANCZOS)
        Image.blend(b, a, .7).save(f, quality=94, subsampling=0); print(f"image {nom} : rendue nette en {time.time() - t:.0f} s", flush=True); return True
    except Exception as e: print(f"::warning::image {nom} : netteté impossible ({str(e)[:150]}), dessin d'origine gardé", flush=True); return False
    finally: tmp.unlink(missing_ok=True)


def illustrer(chemin, lot, nb, sortie, rendu="rendu"):
    h = json.loads(Path(chemin).read_text(encoding="utf-8")); sortie = Path(sortie); sortie.mkdir(parents=True, exist_ok=True); g = zlib.crc32(h["titre"].encode()) % 10 ** 6
    for f, p, r in repartir(h, nb)[lot]:
        deja = reprendre(rendu, f, p, sortie, r)
        if not deja: dessiner(f, p, sortie, g + int(f[:2]) * 10, r)
        nettete(f, sortie, rendu, deja)
