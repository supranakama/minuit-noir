"""Lit et vérifie une histoire (fichier JSON : persos + plans)."""
import json
from pathlib import Path

from .anime import MOUV
from .son import VOL
from .voix import nue

FX = {"neon", "lampe", "brume", "tremble", "coeur", "souffle", "video", "gyro", "eclair", "sombre", "choc", "apercu"}
SONS = set(VOL) | {"silence", "choc"}


class Erreur(ValueError): pass


def verifier(h):
    for k in ("titre", "accroche", "persos", "plans"):
        if not h.get(k): raise Erreur(f"« {k} » manque")
    P = h["plans"]; ids = {p.get("id"): i for i, p in enumerate(P) if p.get("id")}; n = sum(len(nue(p.get("dit", "")).split()) for p in P)
    if not 13 <= len(P) <= 22: raise Erreur(f"{len(P)} plans (il en faut 13 à 22)")
    if not 115 <= n <= 165: raise Erreur(f"{n} mots (il en faut 115 à 165 : la vidéo doit durer moins d'une minute)")
    if len(h["accroche"]) > 30: raise Erreur("accroche trop longue (30 caractères maximum)")
    for i, p in enumerate(P):
        if not nue(p.get("dit", "")): raise Erreur(f"plan {i + 1} sans texte")
        if bool(p.get("image")) == bool(p.get("base")): raise Erreur(f"plan {i + 1} : il faut « image » ou « base »")
        if p.get("base") and (p["base"] not in ids or ids[p["base"]] >= i): raise Erreur(f"plan {i + 1} : base inconnue")
        if p.get("mv", "avance") not in MOUV: raise Erreur(f"plan {i + 1} : mouvement inconnu {p['mv']}")
        for c, V in (("fx", FX), ("sons", SONS)):
            for e in p.get(c, []):
                if e not in V: raise Erreur(f"plan {i + 1} : {c} inconnu {e}")
        for t in (p.get("image", ""), p.get("alt", "")):
            r = t
            for k in h["persos"]: r = r.replace("{" + k + "}", "")
            if "{" in r: raise Erreur(f"plan {i + 1} : personnage inconnu")
        if not .2 <= p.get("bascule", .5) <= .85: raise Erreur(f"plan {i + 1} : bascule hors limites")
    return h


def lire(f):
    try: return verifier(json.loads(Path(f).read_text(encoding="utf-8")))
    except json.JSONDecodeError as e: raise Erreur(f"JSON invalide : {e}") from None


def toutes(d): return sorted(Path(d).glob("e[0-9]*.json"))
