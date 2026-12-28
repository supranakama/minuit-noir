"""Lecture et vérification des histoires (fichiers texte du dossier histoires/)."""
import re
from pathlib import Path

DECORS = ["couloir", "hopital", "hotel", "chambre", "foret", "route", "cave", "maison", "bain", "cimetiere", "ascenseur", "cuisine", "salon", "grenier", "eglise", "bureau", "clinique"]
NUM = {"cuisine": 12, "salon": 13, "grenier": 14, "eglise": 15, "bureau": 16, "clinique": 3}
OBJETS = ["telephone", "tele", "bougie", "photo", "boite", "croix", "ouija", "journal", "horloge", "vitrine"]
CAMERAS = ["avance", "recule", "travelling", "orbite", "plongee", "contre", "gros", "suit", "subjectif", "zoomchoc", "monstre", "fixe"]
PERSOS = ["homme", "femme", "garcon", "fille", "vieux", "vieille", "ombre", "dame", "sourire", "blafard", "poupee", "capuche",
          "policier", "pretre", "medecin", "infirmiere", "enqueteur", "juge", "demon", "possede", "possedee"]
MONSTRES = set(PERSOS[6:12] + PERSOS[18:])
POSES = ["debout", "marche", "dos", "fuit", "assis", "couche", "peur", "bras", "penche", "approche", "levite", "mur", "croix", "torche", "prie", "convulse", "telephone"]
PLACES = ["centre", "fond", "special", "cote"]
FX_IMAGE = {"neon": 1, "eclair": 2, "choc": 4, "glitch": 8, "vhs": 16, "rouge": 32, "noir": 64, "tremble": 128,
            "pluie": 256, "porte": 512, "lampe": 1024, "apparait": 2048,
            "gyro": 8192, "vole": 16384, "chaise": 32768, "mouches": 65536, "visage": 131072, "eau": 262144, "terre": 524288, "lit": 1048576, "leve": 2097152, "siege": 4194304}
FX_SON = {"toc", "coeur", "sonnerie", "pas", "souffle", "grince", "verre", "cri", "comptine", "grave", "sirene", "priere", "boum"}


class Erreur(ValueError):
    pass


def _liste(txt):
    return [x.strip().lower() for x in txt.split(",") if x.strip()]


def lire_texte(brut, nom="histoire"):
    if "---" not in brut:
        raise Erreur(f"{nom} : il manque la ligne --- entre l'en-tête et l'histoire")
    tete, corps = brut.split("---", 1)
    meta = {}
    for l in tete.strip().splitlines():
        if ":" in l:
            k, v = l.split(":", 1)
            meta[k.strip().lower()] = v.strip()
    if not meta.get("titre"):
        raise Erreur(f"{nom} : titre manquant")
    plans = []
    for i, l in enumerate(corps.strip().splitlines(), 1):
        l = l.strip()
        if not l or l.startswith("#"):
            continue
        c = [x.strip() for x in l.split("|")]
        if len(c) != 5:
            raise Erreur(f"{nom}, ligne {i} : il faut 5 parties séparées par | (trouvé {len(c)})")
        decor, cam, act, fx, phrase = c
        decor, cam = decor.lower(), cam.lower()
        if decor not in DECORS + OBJETS:
            raise Erreur(f"{nom}, ligne {i} : décor inconnu « {decor} »")
        if cam not in CAMERAS:
            raise Erreur(f"{nom}, ligne {i} : caméra inconnue « {cam} »")
        acteurs = []
        for j, a in enumerate(_liste(act)):
            m = re.fullmatch(r"(\w+)(?::(\w+))?(?:@(\w+))?", a)
            if not m:
                raise Erreur(f"{nom}, ligne {i} : acteur illisible « {a} »")
            p, pose, place = m[1], m[2] or "debout", m[3] or ("centre" if j == 0 else "fond")
            if p not in PERSOS or pose not in POSES or place not in PLACES:
                raise Erreur(f"{nom}, ligne {i} : acteur inconnu « {a} »")
            acteurs.append((p, pose, place))
        if len(acteurs) > 4:
            raise Erreur(f"{nom}, ligne {i} : 4 acteurs maximum")
        effets = _liste(fx)
        for e in effets:
            if e not in FX_IMAGE and e not in FX_SON:
                raise Erreur(f"{nom}, ligne {i} : effet inconnu « {e} »")
        if not phrase:
            raise Erreur(f"{nom}, ligne {i} : phrase vide")
        plans.append(dict(decor=decor, cam=cam, acteurs=acteurs, effets=effets, phrase=phrase))
    if len(plans) < 8:
        raise Erreur(f"{nom} : trop court ({len(plans)} plans, il en faut au moins 8)")
    mots = sum(len(re.sub(r"<[^>]+>", "", p["phrase"]).split()) for p in plans)
    if not 140 <= mots <= 300:
        raise Erreur(f"{nom} : {mots} mots, il en faut entre 140 et 280")
    return dict(titre=meta["titre"], legende=meta.get("legende", meta["titre"]), tags=meta.get("tags", ""), annee=meta.get("annee", ""), source=meta.get("source", ""), plans=plans, nom=nom)


def lire(chemin):
    chemin = Path(chemin)
    return lire_texte(chemin.read_text(encoding="utf-8"), chemin.stem)


def toutes(dossier):
    return sorted(Path(dossier).glob("d[0-9]*.txt"))
