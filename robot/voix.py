"""Voix off gratuite, lue EN UNE SEULE PRISE et jamais redécoupée : les images et les sous-titres se calent sur elle, pas l'inverse."""
import base64
import difflib
import io
import json
import os
import re
import subprocess
import time
import unicodedata
import urllib.error
import urllib.request
import wave

import numpy as np
from scipy.signal import butter, resample_poly, sosfilt

SR = 44100
API = "https://generativelanguage.googleapis.com/v1beta/interactions"


def nue(t):
    return re.sub(r"\s+", " ", re.sub(r"<[^>]+>", " ", t)).strip()


def energie(x, pas=441):
    n = len(x) // pas; return np.sqrt((x[:n * pas].reshape(n, pas) ** 2).mean(1)) if n else np.zeros(1)


def gemini(textes, cfg):
    cle = os.environ.get("GEMINI_API_KEY", "").strip()
    if not cle: raise RuntimeError("pas de secret GEMINI_API_KEY")
    plein = " ".join(textes); att = len(nue(plein)) / 15; err = ""
    for m in cfg["modeles_gemini"] * 2:
        corps = {"model": m, "input": [{"type": "user_input", "content": [{"type": "text", "text": plein, "annotations": [{"type": "speech_metadata", "style": cfg["style"]}]}]}],
                 "response_format": {"type": "audio"}, "generation_config": {"speech_config": [{"voice": cfg["voix_gemini"]}]}}
        try:
            req = urllib.request.Request(API, json.dumps(corps).encode(), {"Content-Type": "application/json", "x-goog-api-key": cle})
            with urllib.request.urlopen(req, timeout=400) as r: rep = json.loads(r.read())
            d = [c["data"] for s in rep.get("steps", []) if s.get("type") == "model_output" for c in s.get("content", []) if c.get("type") == "audio"]
            if not d: raise ValueError("réponse sans audio")
            d = base64.b64decode(d[-1]); sr = 24000
            if d[:4] == b"RIFF":
                with wave.open(io.BytesIO(d)) as w: sr = w.getframerate(); d = w.readframes(w.getnframes())
            x = np.frombuffer(d[:len(d) // 2 * 2], "<i2").astype(np.float32) / 32768
            if not .5 * att < len(x) / sr < 2.6 * att: raise ValueError(f"durée anormale ({len(x) / sr:.0f} s)")
            print(f"Voix Gemini « {cfg['voix_gemini']} » ({m}), {len(x) / sr:.0f} s", flush=True); return x, sr
        except urllib.error.HTTPError as e: err = f"{e.code} {e.read().decode('utf-8', 'replace')[:300]}"
        except Exception as e: err = str(e)
        print(f"Gemini {m} : {err}", flush=True); time.sleep(25)
    raise RuntimeError(err)


def traiter(x, sr, tempo=1.0):
    """Retouche la voix le moins possible : seuls les très longs blancs sont raccourcis."""
    af = f"atempo={tempo:.3f}," if abs(tempo - 1) > .01 else ""
    p = subprocess.run(["ffmpeg", "-v", "error", "-f", "f32le", "-ar", str(sr), "-ac", "1", "-i", "-", "-af", af + "aresample=44100:resampler=swr", "-f", "f32le", "-ac", "1", "-"], input=np.asarray(x, np.float32).tobytes(), capture_output=True, check=True)
    x = np.frombuffer(p.stdout, np.float32); e = energie(x); act = np.flatnonzero(e > max(.008, e.max() * .03)); a, b = max(act[0] - 6, 0), min(act[-1] + 25, len(e)); out, der = [], a
    for i, j in zip(act[:-1], act[1:]):
        if j - i > 115: out.append(x[der * 441:(i + 50) * 441]); der = j - 45  # plus de 1,15 s de silence -> 0,95 s
    out.append(x[der * 441:b * 441]); f = 441; r = [out[0].copy()]
    for s in out[1:]:  # raccords fondus dans le silence
        s = s.copy(); k = np.linspace(0, 1, f, dtype=np.float32); r[-1][-f:] *= k[::-1]; s[:f] *= k; r.append(s)
    x = np.concatenate(r); x = sosfilt(butter(2, 70, "high", fs=SR, output="sos"), x)
    x = x + .12 * sosfilt(butter(1, [110, 230], "band", fs=SR, output="sos"), x) + .05 * sosfilt(butter(1, 5200, "high", fs=SR, output="sos"), x)
    n = np.sqrt(np.convolve(x ** 2, np.ones(SR // 2) / (SR // 2), "same")) + 1e-4; ref = np.percentile(n, 70); x = x * np.clip((ref / n) ** .18, .85, 1.5)  # chuchotements audibles
    return (x / np.abs(x).max() * .92).astype(np.float32)


def resserrer(x, entendus, debut=.32, suite=.55):
    """Raccourcit les silences (surtout dans les 8 premières secondes, où le spectateur décide de rester) et recale les mots."""
    e = energie(x); s = np.convolve(e, np.ones(3) / 3, "same") < max(.010, np.percentile(e, 95) * .05)
    for a, b, _ in entendus:  # un mot entendu n'est jamais coupé, même chuchoté (seul son début est protégé : son heure de fin déborde souvent sur le silence)
        s[int(a * 100):int(min(b, a + .15) * 100)] = False
    out, enleves, der, i = [], [], 0, 0
    while i < len(s):
        if not s[i]: i += 1; continue
        j = i
        while j < len(s) and s[j]: j += 1
        lim = int((debut if i < 800 else suite) * 100)
        if i > 0 and j < len(s) and j - i > lim + 4: a, b = i + lim // 2, j - (lim - lim // 2); out.append(x[der * 441:a * 441].copy()); enleves.append((a / 100, b / 100)); der = b
        i = j
    out.append(x[der * 441:].copy()); k = np.linspace(0, 1, 441, dtype=np.float32)
    for u, v in zip(out, out[1:]): u[-441:] *= k[::-1]; v[:441] *= k
    t = lambda q: q - sum(min(q, b) - a for a, b in enleves if q > a)
    print(f"Silences resserrés : {sum(b - a for a, b in enleves):.1f} s en moins", flush=True); return np.concatenate(out), [(t(a), t(b), m) for a, b, m in entendus]


def minuter(brut, tempo, maxi):
    """La vidéo entière doit durer moins d'une minute : la voix est à peine accélérée si besoin, sinon on refait une prise."""
    x = traiter(*brut, tempo); d = len(x) / SR
    if d > maxi: x = traiter(*brut, tempo * min(d / (maxi - .6), 1.12)); print(f"Voix resserrée : {d:.1f} s -> {len(x) / SR:.1f} s", flush=True)
    if len(x) / SR > maxi: raise RuntimeError(f"voix trop longue ({len(x) / SR:.0f} s)")
    return x


def lettres(s):
    s = unicodedata.normalize("NFKD", s.lower().replace("œ", "oe")).encode("ascii", "ignore").decode(); return re.sub(r"[^a-z0-9]", "", s)


def mots_de(phrase):
    return re.sub(r"\s+([!?:;»])", "\u00a0\\1", re.sub(r"«\s+", "«\u00a0", nue(phrase))).split(" ")


def ecouter(x, texte):
    """Réécoute l'enregistrement complet et donne l'heure de chaque mot prononcé."""
    from faster_whisper import WhisperModel
    y = resample_poly(x, 160, 441).astype(np.float32); y /= np.abs(y).max() + 1e-6
    m = WhisperModel("large-v3-turbo", device="cpu", compute_type="int8"); S, _ = m.transcribe(y, language="fr", word_timestamps=True, beam_size=5, condition_on_previous_text=False, vad_filter=False)
    return [(w.start, w.end, w.word) for s in S for w in (s.words or [])]


def caler(plans, entendus, x):
    """Aligne le texte ENTIER sur l'enregistrement ENTIER -> par plan : [(mot, début, fin)]. Refuse un alignement douteux."""
    mots = [(i, m) for i, p in enumerate(plans) for m in mots_de(p["dit"])]; A = [(c, k) for k, (_, m) in enumerate(mots) for c in lettres(m)]; B = []
    for d, f, w in entendus: l = lettres(w); B += [(c, d + (f - d) * k / len(l), d + (f - d) * (k + 1) / len(l)) for k, c in enumerate(l)]
    T = [None] * len(mots); vus = [0] * len(mots)
    for b in difflib.SequenceMatcher(None, [c for c, _ in A], [c for c, *_ in B], autojunk=False).get_matching_blocks():
        if b.size < 2: continue
        for k in range(b.size): i = A[b.a + k][1]; _, d, f = B[b.b + k]; T[i] = (min(T[i][0], d), max(T[i][1], f)) if T[i] else (d, f); vus[i] += 1
    T = [t if t and vus[i] >= .5 * max(len(lettres(mots[i][1])), 1) and t[1] - t[0] < 2.5 else None for i, t in enumerate(T)]; der = -1.
    for i, t in enumerate(T):  # l'ordre du temps doit être respecté
        if t and t[0] < der - .02: T[i] = None
        elif t: der = t[0]
    bons = sum(t is not None for t in T); print(f"Sous-titres : {bons}/{len(T)} mots entendus et placés", flush=True)
    if bons < .85 * len(T): raise RuntimeError("la voix ne correspond pas assez au texte")
    pas = 441; e = energie(x, pas); seuil = max(.012, np.percentile(e, 95) * .07); i = 0
    while i < len(T):
        if T[i]: i += 1; continue
        j = i
        while j < len(T) and not T[j]: j += 1
        a = T[i - 1][1] if i else 0.; b = T[j][0] if j < len(T) else len(x) / SR; p = np.cumsum([0] + [len(lettres(mots[k][1])) + 1.5 for k in range(i, j)]); p = p / p[-1]
        for k in range(i, j): T[k] = (a + (b - a) * p[k - i], a + (b - a) * p[k - i + 1])
        i = j
    out = [[] for _ in plans]
    for (i, m), (d, f) in zip(mots, T):
        k = int(d * 100)
        if k + 1 < len(e) and e[k] < seuil:  # début annoncé dans un silence : on avance jusqu'au vrai son
            q = np.flatnonzero(e[k:k + 35] > seuil); d = d + q[0] / 100 if q.size and d + q[0] / 100 < f else d
        out[i].append((m, d, max(f, d + .06)))
    return out
