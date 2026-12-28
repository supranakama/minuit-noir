"""python -m robot preparer | illustrer | fabriquer | verifier"""
import argparse
import json
import os
import sys
from datetime import datetime, timedelta, timezone
from pathlib import Path
from zoneinfo import ZoneInfo

R = Path(__file__).resolve().parent.parent
CFG = json.loads((R / "config.json").read_text(encoding="utf-8")); ETAT = R / "etat.json"; LOTS = CFG.get("machines_par_video", 6)


def creneaux(maintenant, dernier, cfg, marge=14, horizon=60):
    tz = ZoneInfo(cfg["fuseau"]); mini = maintenant + timedelta(hours=marge); out, jour = [], maintenant.astimezone(tz).date()
    if dernier: mini = max(mini, dernier + timedelta(minutes=1))
    for j in range(6):
        for h in sorted(cfg["heures"]):
            hh, mm = map(int, h.split(":")); d = datetime(jour.year, jour.month, jour.day, hh, mm, tzinfo=tz) + timedelta(days=j); d = d.astimezone(timezone.utc)
            if mini <= d <= maintenant + timedelta(hours=horizon): out.append(d)
    return out[:len(cfg["heures"])]


def donner(**v):
    for k, x in v.items():
        print(f"{k}={x}")
        if os.environ.get("GITHUB_OUTPUT"):
            with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as f: f.write(f"{k}={x}\n")


def preparer(a):
    from . import buffer
    from . import histoire as H
    etat = json.loads(ETAT.read_text(encoding="utf-8")) if ETAT.exists() else {"faites": [], "dernier": None}; prog = a.mode == "programmer"; dates = [None]
    if prog and os.environ.get("DECLENCHEUR") == "schedule" and not ETAT.exists(): print("En attente du premier lancement « programmer », à la main."); return donner(videos="[]", lots="[]")
    if prog:
        print("Compte TikTok trouvé :", buffer.canal_tiktok()[2]); dates = creneaux(datetime.now(timezone.utc), datetime.fromisoformat(etat["dernier"]) if etat["dernier"] else None, CFG)
        if not dates: print("Tout est déjà programmé."); return donner(videos="[]", lots="[]")
    libres = [f for f in H.toutes(R / "histoires") if f.name not in etat["faites"]]
    if not prog and a.histoire: libres = [f for f in H.toutes(R / "histoires") if a.histoire in f.name]
    if not libres: sys.exit("Plus aucune histoire en réserve dans le dossier histoires/.")
    V, B = [], []
    for f, d in zip(libres, dates):
        H.lire(f); V.append({"histoire": f.stem, "quand": d.strftime("%Y-%m-%dT%H:%M:%SZ") if d else ""}); B += [{"histoire": f.stem, "lot": i} for i in range(LOTS)]
        if prog: etat["faites"].append(f.name); etat["dernier"] = d.isoformat()
    if prog: ETAT.write_text(json.dumps(etat, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    if prog and len(libres) - len(V) < 6: print(f"::warning::Il ne reste que {len(libres) - len(V)} histoires en réserve.")
    donner(videos=json.dumps(V), lots=json.dumps(B))


def illustrer(a):
    from .illustre import illustrer as f
    f(R / "histoires" / (a.histoire + ".json"), a.lot, LOTS, R / "images")


def fabriquer(a):
    from . import buffer, histoire, video
    from . import voix as V
    h = histoire.lire(R / "histoires" / (a.histoire + ".json")); f = R / "sortie" / (a.histoire + ".mp4"); c = CFG["voix"]; err = None
    for essai in range(3):  # une nouvelle prise si la voix ne colle pas au texte
        try: x = V.traiter(*V.gemini([p["dit"] for p in h["plans"]], c), c.get("tempo", 1.07)); E = V.ecouter(x, ""); V.caler(h["plans"], E, x); break
        except Exception as e: err = e; print("Nouvelle prise de voix :", str(e)[:200], flush=True)
    else: raise SystemExit(f"Voix impossible : {err}")
    video.monter(h, R / "images", f, x, E); print(f"Vidéo prête : {f.name} ({f.stat().st_size / 1e6:.0f} Mo)")
    if a.quand: buffer.programmer(f, "\n".join(s for s in (h.get("legende") or h["titre"], f"{h.get('tags', '')} {CFG['tags']}".strip(), f"Inspiré de faits réels. Source : {h['source']}" if h.get("source") else "") if s), a.quand, CFG)


def verifier(_):
    from . import histoire as H
    for f in H.toutes(R / "histoires"): h = H.lire(f); print("OK ", f.name, len(h["plans"]), "plans")


p = argparse.ArgumentParser(prog="robot"); s = p.add_subparsers(required=True)
q = s.add_parser("preparer"); q.add_argument("--mode", default="test"); q.add_argument("--histoire", default=""); q.set_defaults(f=preparer)
q = s.add_parser("illustrer"); q.add_argument("histoire"); q.add_argument("--lot", type=int, required=True); q.set_defaults(f=illustrer)
q = s.add_parser("fabriquer"); q.add_argument("histoire"); q.add_argument("--quand", default=""); q.set_defaults(f=fabriquer)
s.add_parser("verifier").set_defaults(f=verifier); a = p.parse_args(); a.f(a)
