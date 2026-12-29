"""Envoi vers Buffer : téléversement de la vidéo puis programmation du post TikTok."""
import base64
import datetime as dt
import json
import os
import time
import urllib.error
import urllib.request
from pathlib import Path

from .miniature import INSTANT

API, DEPOT = "https://api.buffer.com", "https://uploads.buffer.com/uploads"


class ErreurBuffer(RuntimeError):
    pass


def cle():
    k = os.environ.get("BUFFER_API_KEY", "").strip()
    if not k:
        raise ErreurBuffer("Le secret BUFFER_API_KEY est vide : ajoute-le dans Settings > Secrets and variables > Actions.")
    return k


def _envoyer(req, essais=3):
    for i in range(essais):
        try:
            with urllib.request.urlopen(req, timeout=600) as r:
                return json.loads(r.read())
        except urllib.error.HTTPError as e:
            corps = e.read().decode("utf-8", "replace")[:600]
            if e.code == 429 and i < essais - 1:
                time.sleep(min(int(e.headers.get("Retry-After") or 30), 300)); continue
            raise ErreurBuffer(f"Buffer a répondu {e.code} : {corps}") from None


def requete(q, **variables):
    req = urllib.request.Request(API, json.dumps({"query": q, "variables": variables}).encode(),
                                 {"Content-Type": "application/json", "Authorization": f"Bearer {cle()}", "User-Agent": "robot-horreur/1.0"})
    r = _envoyer(req)
    if r.get("errors"):
        raise ErreurBuffer("Buffer : " + "; ".join(e.get("message", "?") for e in r["errors"]))
    return r["data"]


def canal_tiktok():
    """Trouve tout seul l'organisation et la chaîne TikTok reliée."""
    for org in requete("query { account { organizations { id name } } }")["account"]["organizations"]:
        oid = json.dumps(org["id"])
        for c in requete("query { channels(input: {organizationId: %s}) { id name service } }" % oid)["channels"]:
            if str(c["service"]).lower() == "tiktok":
                return org["id"], c["id"], c["name"]
    raise ErreurBuffer("Aucun compte TikTok relié à Buffer : connecte-le sur https://account.buffer.com/channels")


def televerser(fichier, organisation):
    d = Path(fichier).read_bytes()
    if len(d) > 100_000_000:
        raise ErreurBuffer(f"Vidéo trop lourde ({len(d) / 1e6:.0f} Mo, maximum 100 Mo)")
    b = lambda s: base64.b64encode(s.encode()).decode()
    req = urllib.request.Request(DEPOT, d, {
        "Authorization": f"Bearer {cle()}", "Tus-Resumable": "1.0.0", "Content-Type": "application/offset+octet-stream",
        "Upload-Length": str(len(d)), "Upload-Metadata": f"filename {b('video.mp4')},organizationId {b(organisation)}", "User-Agent": "robot-horreur/1.0"})
    r = _envoyer(req)
    if r.get("status") == "failed" or not r.get("id"):
        raise ErreurBuffer(f"Téléversement refusé : {r}")
    return r["id"]


POST = """mutation P($input: CreatePostInput!) { createPost(input: $input) {
  ... on PostActionSuccess { post { id dueAt } } ... on MutationError { message } } }"""


def programmer(fichier, texte, quand, cfg):
    # si le rendu a pris du retard (ou a été relancé), on publie au plus tôt
    mini = dt.datetime.now(dt.timezone.utc) + dt.timedelta(minutes=15)
    if dt.datetime.fromisoformat(quand.replace("Z", "+00:00")) < mini:
        quand = mini.strftime("%Y-%m-%dT%H:%M:%SZ")
    org, canal, nom = canal_tiktok()
    video = televerser(fichier, org)
    entree = {"text": texte, "channelId": canal, "schedulingType": cfg.get("publication", "automatic"), "mode": "customScheduled", "dueAt": quand,
              "assets": [{"video": {"id": video, "metadata": {"thumbnailOffset": INSTANT}}}],
              "metadata": {"tiktok": {"isAiGenerated": bool(cfg.get("etiquette_ia", True))}}}
    for i in range(6):
        r = requete(POST, input=entree)["createPost"]
        if r.get("post"):
            print(f"Programmé sur TikTok ({nom}) pour {quand}", flush=True)
            return r["post"]["id"]
        if "processing" not in r.get("message", "").lower():
            break
        time.sleep(10 * (i + 1))
    raise ErreurBuffer(f"Buffer a refusé le post : {r.get('message')}")


def supprimer(post):
    r = requete("mutation S($input: DeletePostInput!) { deletePost(input: $input) { ... on DeletePostSuccess { id } ... on MutationError { message } } }", input={"id": post})["deletePost"]
    if not r.get("id"): raise ErreurBuffer(f"Buffer n'a pas supprimé l'ancienne vidéo : {r.get('message')}")
