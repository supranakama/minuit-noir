"""Voix off gratuite : Gemini (conteur expressif, clé gratuite) puis Kyutai Pocket TTS (sans clé, sur la machine)."""
import base64
import io
import json
import os
import re
import time
import urllib.error
import urllib.request
import wave

import numpy as np
from scipy.signal import butter, resample_poly, sosfilt

SR = 44100
API = "https://generativelanguage.googleapis.com/v1beta/interactions"


def nue(t):
    """Texte sans les balises de jeu comme <whispers>."""
    return re.sub(r"\s+", " ", re.sub(r"<[^>]+>", " ", t)).strip()


def poids(t):
    t = nue(t)
    return len(t) + 5 * len(re.findall(r"[.!?…]", t)) + 2.5 * len(re.findall(r"[,;:]", t)) + 6 * len(re.findall(r"\d", t))


UN = "zéro un deux trois quatre cinq six sept huit neuf dix onze douze treize quatorze quinze seize dix-sept dix-huit dix-neuf".split()
DIX = {2: "vingt", 3: "trente", 4: "quarante", 5: "cinquante", 6: "soixante"}


def en_lettres(n):
    if n < 20: return UN[n]
    if n < 70:
        d, u = divmod(n, 10); return DIX[d] + ("" if not u else " et un" if u == 1 else "-" + UN[u])
    if n < 80: return "soixante et onze" if n == 71 else "soixante-" + UN[n - 60]
    if n < 100: return "quatre-vingts" if n == 80 else "quatre-vingt-" + UN[n - 80]
    if n < 1000:
        c, r = divmod(n, 100); return ("cent" if c == 1 else UN[c] + " cent" + ("s" if not r else "")) + (" " + en_lettres(r) if r else "")
    m, r = divmod(n, 1000); t = "" if m == 1 else re.sub(r"(cent|vingt)s$", r"\1", en_lettres(m)) + " "
    return t + "mille" + (" " + en_lettres(r) if r else "")


def nombres(t):
    t = re.sub(r"(\d) (\d{3})\b", r"\1\2", t)
    return re.sub(r"\d+", lambda m: en_lettres(int(m[0])) if int(m[0]) < 10**6 else m[0], t)


def energie(x, pas=441):
    n = len(x) // pas
    return np.sqrt((x[:n * pas].reshape(n, pas) ** 2).mean(1)) if n else np.zeros(1)


def traiter(x, sr):
    """Coupe les blancs, raccourcit les pauses trop longues et donne du corps à la voix."""
    x = np.asarray(x, np.float32)
    if sr != SR: x = resample_poly(x, SR, sr)
    e = energie(x); act = np.flatnonzero(e > max(.012, e.max() * .035))
    if not act.size: return np.zeros(SR // 2, np.float32)
    a, b = max(act[0] - 4, 0), min(act[-1] + 12, len(e)); morceaux, der = [], a
    for i, j in zip(act[:-1], act[1:]):
        if j - i > 52:  # plus d'une demi-seconde de silence
            morceaux.append(x[der * 441:(i + 26) * 441]); der = j - 22
    morceaux.append(x[der * 441:b * 441]); x = np.concatenate(morceaux)
    x = sosfilt(butter(2, 75, "high", fs=SR, output="sos"), x)
    x = x + .22 * sosfilt(butter(1, [120, 240], "band", fs=SR, output="sos"), x) + .12 * sosfilt(butter(1, 5000, "high", fs=SR, output="sos"), x)
    return x.astype(np.float32)


def niveau(sons):
    """Volume homogène entre les phrases, en laissant les chuchotements un peu plus bas."""
    f = [np.sqrt((s ** 2).mean()) + 1e-6 for s in sons]; ref = np.median(f)
    return [np.tanh(s * .13 / (ref ** .35 * r ** .65)).astype(np.float32) for s, r in zip(sons, f)]


def decouper(x, sr, textes):
    """Retrouve chaque phrase dans l'enregistrement complet grâce aux silences (programmation dynamique)."""
    n = len(textes)
    if n == 1: return [x], 1.0
    pas = sr // 100; e = energie(x, pas); actif = e > max(.012, np.percentile(e, 95) * .07); idx = np.flatnonzero(actif)
    if idx.size < n: raise ValueError("enregistrement vide")
    deb, fin = idx[0], idx[-1] + 1; cand = [(i + 1, j) for i, j in zip(idx[:-1], idx[1:]) if j - i > 12]
    if len(cand) < n - 1: raise ValueError("pas assez de silences")
    mil = np.array([deb] + [(a + b) / 2 for a, b in cand] + [fin]); lg = np.array([0] + [b - a for a, b in cand] + [0]) / 100
    p = np.array([poids(t) for t in textes]); att = p / p.sum() * (fin - deb); K = len(mil); INF = 1e18
    C = np.full((n + 1, K), INF); P = np.zeros((n + 1, K), int); C[0, 0] = 0
    for k in range(1, n + 1):
        for j in range(k, K):
            if (k == n) != (j == K - 1): continue
            d = mil[j] - mil[:j]; c = C[k - 1, :j] + (d - att[k - 1]) ** 2 / (att[k - 1] * 30) - 5.0 * min(lg[j], 1.2)
            q = int(np.argmin(c)); C[k, j], P[k, j] = c[q], q
    if C[n, K - 1] >= INF / 2: raise ValueError("découpage impossible")
    b, j = [K - 1], K - 1
    for k in range(n, 0, -1): j = P[k, j]; b.append(j)
    b = mil[b[::-1]]; r = np.diff(b) / att
    return [x[int(u * pas):int(v * pas)] for u, v in zip(b[:-1], b[1:])], float(max(r.max(), 1 / r.min()))


class Gemini:
    nom = "gemini"

    def __init__(self, cfg, voix=None):
        self.cle = os.environ.get("GEMINI_API_KEY", "").strip()
        if not self.cle: raise RuntimeError("pas de secret GEMINI_API_KEY")
        self.modeles, self.voix, self.style = cfg["modeles_gemini"], voix or cfg["voix_gemini"], cfg["style"]

    def _appel(self, modele, texte):
        corps = {"model": modele, "input": [{"type": "user_input", "content": [{"type": "text", "text": texte, "annotations": [{"type": "speech_metadata", "style": self.style}]}]}],
                 "response_format": {"type": "audio"}, "generation_config": {"speech_config": [{"voice": self.voix}]}}
        req = urllib.request.Request(API, json.dumps(corps).encode(), {"Content-Type": "application/json", "x-goog-api-key": self.cle})
        with urllib.request.urlopen(req, timeout=400) as r: rep = json.loads(r.read())
        audio = [c["data"] for s in rep.get("steps", []) if s.get("type") == "model_output" for c in s.get("content", []) if c.get("type") == "audio"]
        if not audio: raise ValueError("réponse sans audio")
        d = base64.b64decode(audio[-1])
        if d[:4] != b"RIFF": return np.frombuffer(d[:len(d) // 2 * 2], "<i2").astype(np.float32) / 32768, 24000
        with wave.open(io.BytesIO(d)) as w: return np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(np.float32) / 32768, w.getframerate()

    def lire(self, textes):
        plein = "\n<long pause>\n".join(textes); err = None
        for essai, m in enumerate(self.modeles):
            try:
                x, sr = self._appel(m, plein); d = len(x) / sr; att = sum(poids(t) for t in textes) / 17
                if not .45 * att < d < 2.8 * att: raise ValueError(f"durée anormale ({d:.0f} s)")
                morceaux, ecart = decouper(x, sr, textes); print(f"Voix Gemini « {self.voix} » ({m}), {d:.0f} s, écart {ecart:.1f}", flush=True)
                if ecart > 3.2: raise ValueError("phrases mal séparées")
                return [traiter(s, sr) for s in morceaux]
            except urllib.error.HTTPError as e: err = f"{e.code} {e.read().decode('utf-8', 'replace')[:300]}"
            except Exception as e: err = str(e)
            print(f"Gemini {m} : {err}", flush=True)
            if essai < len(self.modeles) - 1: time.sleep(25)
        raise RuntimeError(err)


class Kyutai:
    nom = "kyutai"

    def __init__(self, cfg, voix=None):
        from pocket_tts import TTSModel
        self.m = TTSModel.load_model(language="french_24l"); self.etat = self.m.get_state_for_audio_prompt(voix or cfg["voix_kyutai"])

    def lire(self, textes):
        out = []
        for t in textes:
            x = self.m.generate_audio(self.etat, nombres(nue(t))).detach().cpu().numpy().astype(np.float32).reshape(-1); out.append(traiter(x, self.m.sample_rate))
        print("Voix Kyutai", flush=True)
        return out


class Muette:
    def lire(self, textes): return [np.zeros(int(max(poids(t) / 17.5, .6) * SR), np.float32) for t in textes]


class Voix:
    """Essaie la meilleure voix, puis se replie sur la suivante pour ne jamais bloquer le robot."""
    def __init__(self, cfg): self.cfg = cfg

    def lire(self, textes):
        for C in (Gemini, Kyutai):
            try: return niveau(C(self.cfg).lire(textes))
            except Exception as e: print(f"::warning::Voix {C.nom} indisponible : {str(e)[:250]}", flush=True)
        raise RuntimeError("aucune voix disponible")


def ecrire_wav(chemin, x):
    with wave.open(str(chemin), "wb") as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((np.clip(x, -1, 1) * 32000).astype("<i2").tobytes())
