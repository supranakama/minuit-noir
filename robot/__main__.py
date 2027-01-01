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


def creneaux(maintenant, dernier, cfg):
    """Toujours la veille pour le lendemain : les heures de demain (fuseau de config.json) qui ne sont pas déjà prises."""
    tz = ZoneInfo(cfg["fuseau"]); j = maintenant.astimezone(tz).date() + timedelta(days=1); out = []
    for h in sorted(cfg["heures"]):
        hh, mm = map(int, h.split(":")); d = datetime(j.year, j.month, j.day, hh, mm, tzinfo=tz).astimezone(timezone.utc)
        if d > maintenant + timedelta(hours=2) and (not dernier or d > dernier): out.append(d)
    return out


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
    if not prog and a.histoire: libres = [f for f in H.toutes(R / "histoires") if any(k in f.name for k in a.histoire.replace(",", " ").split())]; dates = [None] * len(libres[:3])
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


def legende(h): return "\n".join(s for s in (h.get("legende") or h["titre"], "👉 Abonne-toi : 3 histoires inspirées de faits réels par jour", "", f"{h.get('tags', '')} {CFG['tags']}".strip(), "", f"Inspiré de faits réels. Source : {h['source']}" if h.get("source") else "")).strip()


def fabriquer(a):
    from . import buffer, histoire, rendu, video
    from . import voix as V
    h = histoire.lire(R / "histoires" / (a.histoire + ".json")); f = R / "sortie" / (a.histoire + ".mp4"); c = CFG["voix"]; err = None; D = R / "rendu"; deja = rendu.voix(h, D)
    if deja: x, E = deja; print("Voix : déjà prête")
    else:
        for essai in range(3):  # une nouvelle prise si la voix ne colle pas au texte
            try: x = V.minuter(V.gemini([p["dit"] for p in h["plans"]], c), c.get("tempo", 1.0), video.VOIX_MAX); E = V.ecouter(x, ""); V.caler(h["plans"], E, x); break
            except Exception as e: err = e; print("Nouvelle prise de voix :", str(e)[:200], flush=True)
        else: raise SystemExit(f"Voix impossible : {err}")
    video.monter(h, R / "images", f, x, E); print(f"Vidéo prête : {f.name} ({f.stat().st_size / 1e6:.0f} Mo)"); post = buffer.programmer(f, legende(h), a.quand, CFG) if a.quand else ""
    rendu.ecrire(h, R / "images", f, x, E, D, histoire=a.histoire, quand=a.quand, post=post)


def reparer(a):
    """Redessine seulement les images citées, refait la vidéo avec la même voix et remplace celle qui attend dans Buffer."""
    import random
    from . import buffer, histoire, illustre, rendu, video
    h = histoire.lire(R / "histoires" / (a.histoire + ".json")); D = R / "rendu"; I = R / "images"; I.mkdir(exist_ok=True); info = json.loads((D / "info.json").read_text(encoding="utf-8")); refaire = a.plans.replace(",", " ").split()
    T = [x for g in illustre.lots(h) for x in g]; inconnus = set(refaire) - {x[0] for x in T}
    if inconnus or len(refaire) > 10: raise SystemExit(f"Images inconnues ou trop nombreuses : {inconnus or refaire}")
    quand = info.get("quand", ""); futur = lambda: datetime.fromisoformat(quand.replace("Z", "+00:00")) > datetime.now(timezone.utc) + timedelta(minutes=20)
    if quand and not futur(): raise SystemExit("Cette vidéo est déjà publiée ou sur le point de l'être : on n'y touche plus.")
    for nom, p, r in T:  # l'image de départ passe toujours avant sa variante
        info["images"][nom] = illustre.empreinte(p, r) if nom not in refaire else ""
    (D / "info.json").write_text(json.dumps(info, ensure_ascii=False), encoding="utf-8")
    for nom, p, r in T:
        deja = nom not in refaire and illustre.reprendre(D, nom, p, I, r)
        if not deja: illustre.dessiner(nom, p, I, random.randrange(10 ** 6), r)
        illustre.nettete(nom, I, D, deja)
    v = rendu.voix(h, D)
    if not v: raise SystemExit("Le texte a changé : relance plutôt une fabrication complète (mode test).")
    f = R / "sortie" / (a.histoire + ".mp4"); video.monter(h, I, f, *v); post = ""
    if quand:  # sans numéro de publication (fabrication ratée puis refaite), on programme simplement
        if not futur(): raise SystemExit("Trop tard pour remplacer la vidéo : l'ancienne reste programmée.")
        post = buffer.programmer(f, legende(h), quand, CFG)
        if info.get("post"):
            try: buffer.supprimer(info["post"])
            except Exception: buffer.supprimer(post); raise
            print("Ancienne vidéo remplacée dans Buffer")
    rendu.ecrire(h, I, f, *v, D, histoire=a.histoire, quand=quand, post=post)


def verifier(_):
    from . import histoire as H
    faites = json.loads(ETAT.read_text(encoding="utf-8"))["faites"] if ETAT.exists() else []
    for f in H.toutes(R / "histoires"):
        if f.name not in faites: h = H.lire(f); print("OK ", f.name, len(h["plans"]), "plans,", sum(len(H.nue(p["dit"]).split()) for p in h["plans"]), "mots")


p = argparse.ArgumentParser(prog="robot"); s = p.add_subparsers(required=True)
q = s.add_parser("preparer"); q.add_argument("--mode", default="test"); q.add_argument("--histoire", default=""); q.set_defaults(f=preparer)
q = s.add_parser("illustrer"); q.add_argument("histoire"); q.add_argument("--lot", type=int, required=True); q.set_defaults(f=illustrer)
q = s.add_parser("fabriquer"); q.add_argument("histoire"); q.add_argument("--quand", default=""); q.set_defaults(f=fabriquer)
q = s.add_parser("reparer"); q.add_argument("histoire"); q.add_argument("--plans", required=True); q.set_defaults(f=reparer)
s.add_parser("verifier").set_defaults(f=verifier); a = p.parse_args(); a.f(a)
