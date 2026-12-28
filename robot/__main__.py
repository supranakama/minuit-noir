"""python -m robot preparer | fabriquer | verifier"""
import argparse
import json
import os
import sys
from datetime import datetime, timedelta, timezone
from pathlib import Path
from zoneinfo import ZoneInfo

from . import buffer, gemini
from . import histoire as H

R = Path(__file__).resolve().parent.parent
CFG = json.loads((R / "config.json").read_text(encoding="utf-8"))
ETAT = R / "etat.json"


def creneaux(maintenant, dernier, cfg, marge=14, horizon=60):
    """Prochaines heures de publication libres (la veille pour le lendemain)."""
    tz = ZoneInfo(cfg["fuseau"]); mini = maintenant + timedelta(hours=marge)
    if dernier: mini = max(mini, dernier + timedelta(minutes=1))
    out, jour = [], maintenant.astimezone(tz).date()
    for j in range(6):
        for h in sorted(cfg["heures"]):
            hh, mm = map(int, h.split(":")); d = datetime(jour.year, jour.month, jour.day, hh, mm, tzinfo=tz) + timedelta(days=j)
            d = d.astimezone(timezone.utc)
            if mini <= d <= maintenant + timedelta(hours=horizon): out.append(d)
    return out[:len(cfg["heures"])]


def sortie_github(cle, valeur):
    print(f"{cle}={valeur}")
    if os.environ.get("GITHUB_OUTPUT"):
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as f: f.write(f"{cle}={valeur}\n")


def preparer(a):
    etat = json.loads(ETAT.read_text(encoding="utf-8")) if ETAT.exists() else {"faites": [], "dernier": None}
    programmer = a.mode == "programmer"; dates = [None]
    if programmer and os.environ.get("DECLENCHEUR") == "schedule" and not ETAT.exists():
        print("En attente : le premier lancement « programmer » se fait à la main, une fois la voix validée."); return sortie_github("liste", "[]")
    if programmer:
        print("Compte TikTok trouvé :", buffer.canal_tiktok()[2])
        dates = creneaux(datetime.now(timezone.utc), datetime.fromisoformat(etat["dernier"]) if etat["dernier"] else None, CFG)
        if not dates:
            print("Tout est déjà programmé pour les deux prochains jours."); return sortie_github("liste", "[]")
    libres = [f for f in H.toutes(R / "affaires") if f.name not in etat["faites"]]
    if programmer and len(libres) < 2 * len(dates) and os.environ.get("GEMINI_API_KEY", "").strip():
        libres += gemini.ecrire(R / "affaires", len(dates), CFG["modeles_texte"])
    if not libres:
        sys.exit("Plus aucune histoire en réserve : ajoute des fichiers dans affaires/ ou un secret GEMINI_API_KEY.")
    if programmer and len(libres) - len(dates) < 6:
        print(f"::warning::Il ne reste que {max(len(libres) - len(dates), 0)} histoires en réserve.")
    liste = []
    for f, d in zip(libres, dates):
        H.lire(f); liste.append({"histoire": f.name, "quand": d.strftime("%Y-%m-%dT%H:%M:%SZ") if d else ""})
        if programmer: etat["faites"].append(f.name); etat["dernier"] = d.isoformat()
    if programmer: ETAT.write_text(json.dumps(etat, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    sortie_github("liste", json.dumps(liste, ensure_ascii=False))


def fabriquer(a):
    from .video import fabriquer as rendre
    from .voix import Muette, Voix
    h = H.lire(R / "affaires" / a.histoire)
    f, _ = rendre(h, Muette() if a.sans_voix else Voix(CFG["voix"]), R / "sortie" / (Path(a.histoire).stem + ".mp4"), dict(CFG, **({"largeur_3d": a.largeur} if a.largeur else {})))
    print(f"Vidéo prête : {f} ({f.stat().st_size / 1e6:.0f} Mo)")
    if a.quand:
        buffer.programmer(f, "\n".join(x for x in (h["legende"], f"{h['tags']} {CFG['tags']}".strip(), f"Source : {h['source']}" if h["source"] else "", CFG.get("credit", "")) if x), a.quand, CFG)


def essai_voix(_):
    """Fabrique de courts extraits pour choisir la voix, sans rendu vidéo ni publication."""
    import time
    from .voix import SR, Gemini, Kyutai, ecrire_wav, niveau
    import numpy as np
    textes = [p["phrase"] for p in H.lire(H.toutes(R / "affaires")[0])["plans"]][3:12]; (R / "sortie").mkdir(exist_ok=True); ok = 0
    for C, v in [(Gemini, "Algenib"), (Gemini, "Charon"), (Gemini, "Enceladus"), (Kyutai, "estelle")]:
        try:
            s = niveau(C(CFG["voix"], v).lire(textes)); ecrire_wav(R / "sortie" / f"voix-{C.nom}-{v}.wav", np.concatenate([np.concatenate([x, np.zeros(SR // 5, np.float32)]) for x in s])); ok += 1
        except Exception as e: print(f"::warning::{C.nom} {v} : {str(e)[:250]}", flush=True)
        if C is Gemini and os.environ.get("GEMINI_API_KEY"): time.sleep(22)
    if not ok: sys.exit("Aucune voix n'a fonctionné.")


def verifier(_):
    ko = 0
    for f in H.toutes(R / "affaires"):
        try:
            h = H.lire(f); print("OK ", f.name, sum(len(p["phrase"].split()) for p in h["plans"]), "mots,", len(h["plans"]), "plans")
        except H.Erreur as e: ko += 1; print("ERREUR", e)
    sys.exit(1 if ko else 0)


p = argparse.ArgumentParser(prog="robot"); s = p.add_subparsers(required=True)
q = s.add_parser("preparer"); q.add_argument("--mode", choices=["test", "programmer"], default="test"); q.set_defaults(f=preparer)
q = s.add_parser("fabriquer"); q.add_argument("histoire"); q.add_argument("--quand", default=""); q.add_argument("--sans-voix", action="store_true"); q.add_argument("--largeur", type=int); q.set_defaults(f=fabriquer)
s.add_parser("voix").set_defaults(f=essai_voix)
s.add_parser("verifier").set_defaults(f=verifier)
a = p.parse_args()
try:
    a.f(a)
except (H.Erreur, buffer.ErreurBuffer) as e:
    sys.exit(f"::error::{e}")
