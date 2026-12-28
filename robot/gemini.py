"""Relais facultatif : quand la réserve d'histoires baisse, Gemini (offre gratuite) en écrit de nouvelles."""
import json
import os
import re
import time
import unicodedata
import urllib.request
from pathlib import Path

from . import histoire as H

CONSIGNE = """Tu écris des histoires d'horreur courtes et ORIGINALES en français pour des vidéos TikTok animées en 3D.
Écris UNE histoire à la première personne : accroche immédiate, tension qui monte, chute glaçante dans la dernière ligne.
150 à 190 mots, phrases courtes faites pour être dites à voix haute, nombres écrits en lettres.
Peur suggérée seulement : ni gore, ni torture, ni suicide ou automutilation, ni contenu sexuel, ni maltraitance d'enfant, aucune personne ou marque réelle, aucun personnage connu.

FORMAT STRICT, sans rien d'autre autour :
titre: (6 mots maximum)
tags: #motcle1 #motcle2
---
puis 14 ou 15 lignes : decor | camera | acteurs | effets | phrase

decor : {decors}
camera : {cameras}
acteurs (0 à 3, séparés par des virgules) : personnage:pose@place. Personnages humains : homme femme garcon fille vieux vieille. Monstres : ombre (géante noire aux yeux blancs), dame (robe blanche, cheveux sur le visage), sourire (homme en costume au sourire immense), blafard (enfant pâle), poupee, capuche (yeux rouges).
poses : {poses}. places : {places}. (special = armoire, bout du couloir, haut des marches, ou reflet du miroir dans bain)
effets (0 à 3) : {effets}
La dernière ligne utilise la caméra zoomchoc, un seul monstre @cote et l'effet choc. L'effet choc ne sert qu'une fois.

EXEMPLE :
{exemple}

Titres déjà utilisés, à ne pas imiter : {titres}
"""


def nom_fichier(n, titre):
    s = re.sub(r"[^a-z0-9]+", "-", unicodedata.normalize("NFKD", titre).encode("ascii", "ignore").decode().lower()).strip("-")
    return f"{n:03d}-{s[:50] or 'histoire'}.txt"


def demander(modele, texte):
    req = urllib.request.Request(f"https://generativelanguage.googleapis.com/v1beta/models/{modele}:generateContent",
                                 json.dumps({"contents": [{"parts": [{"text": texte}]}], "generationConfig": {"temperature": 1.0}}).encode(),
                                 {"Content-Type": "application/json", "x-goog-api-key": os.environ["GEMINI_API_KEY"].strip()})
    with urllib.request.urlopen(req, timeout=180) as r:
        return "".join(p.get("text", "") for p in json.loads(r.read())["candidates"][0]["content"]["parts"])


def ecrire(dossier, combien, modeles):
    dossier = Path(dossier); faites = []
    for _ in range(combien):
        existantes = H.toutes(dossier); titres = [H.lire(f)["titre"] for f in existantes]
        demande = CONSIGNE.format(decors=" ".join(H.DECORS + H.OBJETS), cameras=" ".join(H.CAMERAS), poses=" ".join(H.POSES), places=" ".join(H.PLACES),
                                  effets=" ".join(list(H.FX_IMAGE) + sorted(H.FX_SON)), exemple=existantes[0].read_text(encoding="utf-8"), titres=", ".join(titres[-80:]))
        plus = ""
        for essai in range(5):
            try:
                txt = re.sub(r"```\w*", "", demander(modeles[essai % len(modeles)], demande + plus)).strip()
                h = H.lire_texte(txt, "gemini")
                if h["titre"].lower() in [t.lower() for t in titres]:
                    raise H.Erreur("titre déjà utilisé")
                n = max([int(m[0]) for f in existantes if (m := re.match(r"\d+", f.name))] + [0]) + 1
                f = dossier / nom_fichier(n, h["titre"]); f.write_text(txt + "\n", encoding="utf-8"); faites.append(f)
                print("Nouvelle histoire :", h["titre"], flush=True); break
            except H.Erreur as e:
                plus = f"\nTa réponse précédente était invalide ({e}). Respecte exactement le format."
            except Exception as e:  # quota, réseau, modèle retiré : on essaie le modèle suivant
                print("Gemini indisponible :", str(e)[:150], flush=True)
            time.sleep(15)
    return faites
