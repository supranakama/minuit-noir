"""Voix off gratuite avec Piper (synthèse vocale libre, exécutée sur la machine)."""
import json
import re
import urllib.request
import wave
from pathlib import Path

import numpy as np
from scipy.signal import butter, resample, resample_poly, sosfilt

SR = 44100
URL = "https://huggingface.co/rhasspy/piper-voices/resolve/main/{l}/{p}/{n}/{q}/{v}.onnx"


def telecharger(nom, dossier):
    dossier = Path(dossier)
    dossier.mkdir(parents=True, exist_ok=True)
    pays, n, q = nom.split("-")
    url = URL.format(l=pays[:2], p=pays, n=n, q=q, v=nom)
    for suf in ("", ".json"):
        f = dossier / f"{nom}.onnx{suf}"
        if not f.exists():
            print("Téléchargement de la voix :", f.name, flush=True)
            tmp = f.with_suffix(".tmp")
            urllib.request.urlretrieve(url + suf, tmp)
            tmp.rename(f)
    return dossier / f"{nom}.onnx"


class Voix:
    def __init__(self, cfg, dossier):
        from piper import PiperVoice, SynthesisConfig
        modele = telecharger(cfg["modele"], dossier)
        self.v = PiperVoice.load(str(modele))
        ids = json.loads(Path(f"{modele}.json").read_text(encoding="utf-8")).get("speaker_id_map") or {}
        loc = ids.get(cfg.get("locuteur", ""), 0 if ids else None)
        self.conf = SynthesisConfig(speaker_id=loc, length_scale=float(cfg.get("lenteur", 1.05)))
        self.grave = float(cfg.get("grave", 0.96))
        self.tmp = Path(dossier) / "_phrase.wav"

    def dire(self, texte, monstre=False):
        with wave.open(str(self.tmp), "wb") as w:
            self.v.synthesize_wav(texte, w, syn_config=self.conf)
        with wave.open(str(self.tmp), "rb") as w:
            sr = w.getframerate()
            x = np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(np.float32) / 32768
        return traiter(x, sr, self.grave * (0.76 if monstre else 1))


class Muette:
    """Pour tester l'image sans installer Piper : silence de la bonne durée."""
    def dire(self, texte, monstre=False):
        d = len(texte) / 15.0 + 0.22 * len(re.findall(r"[,.;:!?…]", texte))
        return np.zeros(int(max(d, 0.7) * SR), np.float32)


def traiter(x, sr, hauteur):
    if x.size == 0:
        return np.zeros(SR // 2, np.float32)
    x = resample_poly(x, SR, sr) if sr != SR else x
    if hauteur != 1:
        x = resample(x, int(len(x) / hauteur))
    act = np.flatnonzero(np.abs(x) > 0.012)
    if act.size:
        x = x[max(act[0] - 1200, 0): act[-1] + 3000]
    x = sosfilt(butter(2, 85, "high", fs=SR, output="sos"), x)
    x = x + 0.25 * sosfilt(butter(1, [140, 260], "band", fs=SR, output="sos"), x)
    x = np.tanh(x / (np.percentile(np.abs(x), 99.5) + 1e-6) * 1.15) * 0.8
    return x.astype(np.float32)
