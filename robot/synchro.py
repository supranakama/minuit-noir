"""Cale chaque mot des sous-titres sur la voix réelle.
1) faster-whisper écoute l'enregistrement et donne l'heure de chaque mot ; 2) sinon, on se sert des silences et de l'énergie de la voix."""
import difflib
import re
import unicodedata

import numpy as np
from scipy.signal import resample_poly

from .voix import SR, decouper, energie, nue, poids


def mots_de(phrase):
    """Mots affichés, ponctuation isolée recollée au mot précédent."""
    return re.sub(r"\s+([!?:;»])", "\u00a0\\1", re.sub(r"«\s+", "«\u00a0", nue(phrase))).split(" ")


def lettres(s):
    s = unicodedata.normalize("NFKD", s.lower().replace("œ", "oe")).encode("ascii", "ignore").decode()
    return re.sub(r"[^a-z0-9]", "", s)


def par_energie(x, mots):
    """Heures (début, fin) de chaque mot dans l'extrait x, d'après les silences réels."""
    pas = SR // 100; e = energie(x, pas); actif = e > max(.012, np.percentile(e, 95) * .09); idx = np.flatnonzero(actif)
    if idx.size < 4: 
        b = np.linspace(0, len(x) / SR, len(mots) + 1); return list(zip(b[:-1], b[1:]))
    groupes, g = [], []
    for m in mots:
        g.append(m)
        if m[-1:] in ".,;:!?…»": groupes.append(g); g = []
    if g: groupes.append(g)
    while True:  # chaque groupe de mots est attribué à un morceau de voix séparé par un vrai silence
        try:
            seg, ecart = decouper(x, SR, [" ".join(q) for q in groupes])
            if ecart < 2.6 or len(groupes) == 1: break
        except ValueError: pass
        if len(groupes) == 1: seg = [x]; break
        k = int(np.argmin([poids(" ".join(q)) for q in groupes])); k = min(k, len(groupes) - 2); groupes[k:k + 2] = [groupes[k] + groupes[k + 1]]
    out = []; t0 = (idx[0] * pas) / SR if len(groupes) > 1 else 0
    for s, q in zip(seg, groupes):
        a = np.flatnonzero(energie(s, pas) > max(.012, np.percentile(e, 95) * .09)); a = a if a.size else np.arange(max(len(s) // pas, 1))
        p = np.cumsum([0] + [len(lettres(m)) + 1.6 for m in q]); pos = np.clip((p / p[-1] * (a.size - 1)).round().astype(int), 0, a.size - 1); T = t0 + a[pos] * .01
        out += [(T[i], max(T[i + 1], T[i] + .05)) for i in range(len(q))]; t0 += len(s) / SR
    return out


def aligner(mots, entendus):
    """Associe les lettres du texte à celles entendues, puis en déduit l'heure de chaque mot (None si non retrouvé)."""
    A = [(c, i) for i, m in enumerate(mots) for c in lettres(m)]; B = []
    for d, f, w in entendus:
        l = lettres(w); B += [(c, d + (f - d) * k / len(l), d + (f - d) * (k + 1) / len(l)) for k, c in enumerate(l)]
    out = [None] * len(mots); vus = [0] * len(mots)
    for b in difflib.SequenceMatcher(None, [c for c, _ in A], [c for c, *_ in B], autojunk=False).get_matching_blocks():
        for k in range(b.size):
            i = A[b.a + k][1]; _, d, f = B[b.b + k]; out[i] = (min(out[i][0], d), max(out[i][1], f)) if out[i] else (d, f); vus[i] += 1
    return [o if o and vus[i] >= .5 * max(len(lettres(m)), 1) and o[1] - o[0] < 2.2 else None for i, (o, m) in enumerate(zip(out, mots))]


def ecouter(piste, texte):
    from faster_whisper import WhisperModel
    x = resample_poly(piste, 160, 441).astype(np.float32); m = WhisperModel("small", device="cpu", compute_type="int8")
    seg, _ = m.transcribe(x / (np.abs(x).max() + 1e-6) * .9, language="fr", word_timestamps=True, beam_size=5, vad_filter=False, condition_on_previous_text=False, initial_prompt=texte[:400])
    return [(w.start, w.end, w.word) for s in seg for w in (s.words or [])]


def caler(pistes, phrases, duree):
    """pistes = [(début, signal)] -> pour chaque phrase : [(mot, début, fin)] en secondes dans la vidéo."""
    mots = [mots_de(p) for p in phrases]; base = [[(d + a, d + b) for a, b in par_energie(s, m)] for (d, s), m in zip(pistes, mots)]
    if not any(np.abs(s).max() > .01 for _, s in pistes): return [[(m, *t) for m, t in zip(ms, b)] for ms, b in zip(mots, base)]
    try:
        piste = np.zeros(int(duree * SR), np.float32)
        for d, s in pistes: i = int(d * SR); piste[i:i + len(s)] += s[:max(len(piste) - i, 0)]
        ent = ecouter(piste, " ".join(nue(p) for p in phrases)); bons = tot = 0
        for k, ((d, s), ms) in enumerate(zip(pistes, mots)):
            fin = d + len(s) / SR; r = aligner(ms, [w for w in ent if w[1] > d - .15 and w[0] < fin + .15]); tot += len(ms)
            for i, t in enumerate(r):
                if t and abs(t[0] - base[k][i][0]) < 1.6: base[k][i] = (max(t[0], d), min(max(t[1], t[0] + .05), fin + .1)); bons += 1
                else:  # mot non reconnu : on le place entre ses voisins reconnus
                    g = next((j for j in range(i - 1, -1, -1) if r[j]), None); h = next((j for j in range(i + 1, len(ms)) if r[j]), None)
                    if g is not None and h is not None and r[h][0] > r[g][1]:
                        u, n = r[g][1], h - g - 1; w = (r[h][0] - u) / n; base[k][i] = (u + w * (i - g - 1), u + w * (i - g))
        print(f"Sous-titres calés sur la voix : {bons}/{tot} mots reconnus", flush=True)
    except Exception as e: print(f"::warning::Synchronisation précise indisponible, calage sur les silences : {str(e)[:200]}", flush=True)
    out = []
    for ms, b in zip(mots, base):
        t = 0; l = []
        for m, (a, f) in zip(ms, b): a = max(a, t); f = max(f, a + .05); l.append((m, a, f)); t = a + .03
        out.append(l)
    return out
