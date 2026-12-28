import json,subprocess,time,wave,numpy as np
from pathlib import Path
import voix; from scipy.signal import resample_poly
C=json.load(open('config.json'))['voix']; Path('res').mkdir(exist_ok=True); T=[l.strip() for l in open('texte.txt') if l.strip()]
STY={'a':C['style'],'b':"a French storyteller telling a true horror story to one friend at night: clear, natural and intimate, every word easy to understand, calm at the start, then slower and tenser, fear creeping into the voice, short silences before each reveal, never theatrical, never an announcer"}
from faster_whisper import WhisperModel
M=WhisperModel('large-v3-turbo',device='cpu',compute_type='int8')
for k,s in STY.items():
    C['style']=s; g=voix.Gemini(C)
    for m in g.modeles:
        try: x,sr=g._appel(m,'\n\n'.join(T)); break
        except Exception as e: print(m,str(e)[:300]); time.sleep(20)
    else: continue
    w=wave.open(f'/tmp/{k}.wav','wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr); w.writeframes((np.clip(x,-1,1)*32000).astype('<i2').tobytes()); w.close()
    subprocess.run(['ffmpeg','-v','error','-y','-i',f'/tmp/{k}.wav','-c:a','libopus','-b:a','64k',f'res/{k}.ogg'],check=True)
    t=time.time(); y=resample_poly(x,16000,sr).astype(np.float32); y/=abs(y).max()+1e-6
    S,_=M.transcribe(y,language='fr',word_timestamps=True,beam_size=5,condition_on_previous_text=False,vad_filter=False)
    W=[(round(a.start,3),round(a.end,3),a.word,round(a.probability,2)) for q in S for a in q.words]
    json.dump({'modele':m,'duree':len(x)/sr,'mots':W},open(f'res/{k}.json','w'),ensure_ascii=False); print(k,m,len(x)/sr,len(W),time.time()-t,''.join(a[2] for a in W))
