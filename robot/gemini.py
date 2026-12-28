"""Relais facultatif : nouvelles histoires VRAIES. Gemini n'écrit qu'à partir d'un article Wikipédia téléchargé, jamais de mémoire."""
import json
import os
import re
import time
import unicodedata
import urllib.parse
import urllib.request
from pathlib import Path

from . import histoire as H

CONSIGNE = """Tu écris le script d'une vidéo TikTok qui raconte une HISTOIRE VRAIE effrayante, en français parlé, à partir de l'ARTICLE ci-dessous.

RÈGLES DE VÉRITÉ
- N'utilise QUE des faits présents dans l'article. N'invente aucun détail, chiffre, dialogue ni lieu.
- Ce qui est une rumeur ou une croyance doit être dit comme tel. Si une explication existe, donne-la.
- Pas de gore, pas de description de suicide, aucun détail sexuel, aucune accusation contre une personne non condamnée. Ne nomme pas les victimes récentes.
- Si l'article ne permet pas une bonne histoire effrayante, réponds seulement : NON

RÈGLE D'IMAGE
- Chaque ligne doit MONTRER exactement ce que dit la phrase : policiers à l'écran si on parle de la police, prêtre pour un prêtre, cuisine si ça se passe dans la cuisine, objet cité = décor objet. Effets utiles : gyro (voiture de police), vole (objets volants), chaise (chaise qui glisse), mouches, eau (flaque), visage (visage au sol, cuisine), terre (tas de terre au sol, cuisine), lit (le lit se soulève, chambre), siege (chaise au milieu, avec un personnage assis), leve (cette chaise s'élève avec le personnage assis dessus). Poses utiles : levite, mur (marche au mur), croix, torche, prie, convulse, telephone.

RÈGLES D'ÉCRITURE
- 1re phrase : le fait le plus glaçant, sans introduction. Lieu et date dans la 2e. Phrases très courtes, au présent. Une révélation toutes les deux lignes.
- 170 à 215 mots. Dernière ligne : une question ou une image qui reste en tête. Tu peux commencer 1 ou 2 lignes par <whispers>.

FORMAT STRICT, sans rien d'autre autour :
titre: (6 mots maximum)
annee: (année des faits)
tags: #motcle1 #motcle2
---
puis 15 ou 16 lignes : decor | camera | acteurs | effets | phrase

decor : {decors}
camera : {cameras}
acteurs (0 à 3, séparés par des virgules) : personnage:pose@place. Humains : homme femme garcon fille vieux vieille policier pretre medecin infirmiere enqueteur juge. Figures inquiétantes : ombre (géante noire) dame (morte aux cheveux mouillés) sourire blafard (enfant mort) poupee capuche (moine) demon possede (garçon) possedee (femme)
poses : {poses}. places : {places}
effets (0 à 3) : {effets}
Une seule ligne utilise zoomchoc avec l'effet choc et une figure @cote, au moment le plus fort.

EXEMPLE DE FORMAT ET DE TON :
{exemple}

ARTICLE ({titre}) :
{article}
"""


def nom_fichier(n, titre):
    s = re.sub(r"[^a-z0-9]+", "-", unicodedata.normalize("NFKD", titre).encode("ascii", "ignore").decode().lower()).strip("-")
    return f"d{n:03d}-{s[:50] or 'histoire'}.txt"


def wikipedia(langue, titre):
    q = urllib.parse.urlencode({"action": "query", "prop": "extracts", "explaintext": 1, "redirects": 1, "format": "json", "titles": titre})
    req = urllib.request.Request(f"https://{langue}.wikipedia.org/w/api.php?{q}", headers={"User-Agent": "robot-histoires/1.0 (https://github.com)"})
    with urllib.request.urlopen(req, timeout=60) as r: pages = json.loads(r.read())["query"]["pages"]
    return next(iter(pages.values())).get("extract", "")[:24000]


def demander(modele, texte):
    req = urllib.request.Request(f"https://generativelanguage.googleapis.com/v1beta/models/{modele}:generateContent",
                                 json.dumps({"contents": [{"parts": [{"text": texte}]}], "generationConfig": {"temperature": 0.8}}).encode(),
                                 {"Content-Type": "application/json", "x-goog-api-key": os.environ["GEMINI_API_KEY"].strip()})
    with urllib.request.urlopen(req, timeout=180) as r:
        return "".join(p.get("text", "") for p in json.loads(r.read())["candidates"][0]["content"]["parts"])


def ecrire(dossier, combien, modeles):
    dossier = Path(dossier); faites = []; sujets = [l.strip() for l in (dossier.parent / "sujets.txt").read_text(encoding="utf-8").splitlines() if ":" in l and not l.startswith("#")]
    deja = " ".join(f.read_text(encoding="utf-8") for f in H.toutes(dossier))
    for sujet in sujets:
        if len(faites) >= combien: break
        langue, titre = [x.strip() for x in sujet.split(":", 1)]
        if f"« {titre} »" in deja: continue
        try: article = wikipedia(langue, titre)
        except Exception as e: print("Wikipédia :", titre, str(e)[:120], flush=True); continue
        if len(article) < 1500: print("Article absent ou trop court :", titre, flush=True); continue
        base = CONSIGNE.format(decors=" ".join(H.DECORS + H.OBJETS), cameras=" ".join(H.CAMERAS), poses=" ".join(H.POSES), places=" ".join(H.PLACES), effets=" ".join(list(H.FX_IMAGE) + sorted(H.FX_SON - {"grave"})),
                               exemple=H.toutes(dossier)[0].read_text(encoding="utf-8"), titre=titre, article=article); plus = ""
        for essai in range(4):
            try:
                txt = re.sub(r"```\w*", "", demander(modeles[essai % len(modeles)], base + plus)).strip()
                if txt.upper().startswith("NON"): print("Sujet écarté :", titre, flush=True); break
                txt = re.sub(r"^source:.*\n", "", txt, flags=re.M).replace("---", f"source: Wikipédia, « {titre} »\n---", 1); h = H.lire_texte(txt, "gemini")
                n = max([int(m[1]) for f in H.toutes(dossier) if (m := re.match(r"d(\d+)", f.name))] + [0]) + 1
                f = dossier / nom_fichier(n, h["titre"]); f.write_text(txt + "\n", encoding="utf-8"); faites.append(f); print("Nouvelle histoire vraie :", h["titre"], flush=True); break
            except H.Erreur as e: plus = f"\nTa réponse précédente était invalide ({e}). Respecte exactement le format."
            except Exception as e: print("Gemini indisponible :", str(e)[:150], flush=True)
            time.sleep(15)
    return faites
