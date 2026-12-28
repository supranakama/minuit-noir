import json,subprocess,time,urllib.request,os,numpy as np
from pathlib import Path
import voix; from scipy.signal import resample_poly
K=os.environ['GEMINI_API_KEY'].strip(); Path('res').mkdir(exist_ok=True); L=[]
try:
    r=json.loads(urllib.request.urlopen(urllib.request.Request('https://generativelanguage.googleapis.com/v1beta/models?pageSize=200',headers={'x-goog-api-key':K})).read()); L=[m['name'][7:] for m in r['models'] if 'tts' in m['name'] or 'audio' in m['name']]
except Exception as e: print(e)
print('MODELES',L); open('res/modeles.txt','w').write('\n'.join(L))
T=[l.strip() for l in open('texte.txt') if l.strip()]; C=json.load(open('config.json'))['voix']
N="A real person quietly telling a friend, late at night, something that truly happened and still scares him. Spontaneous everyday spoken French, not read aloud: words run together naturally, relaxed articulation, audible breaths, uneven rhythm, small hesitations, pitch moving a lot. Starts almost casual, then the voice tightens, speeds up with fear during the search, almost stops breathing before the discovery. Never a narrator, never an announcer, never theatrical, no equal pauses between sentences."
pro=[m for m in L if 'pro' in m and 'tts' in m]
E=[('1-charon',None,'Charon'),('2-algieba',None,'Algieba'),('3-enceladus',None,'Enceladus'),('4-iapetus',None,'Iapetus')]
if pro: E.append(('5-charon-pro',sorted(pro)[-1],'Charon'))
from faster_whisper import WhisperModel
M=WhisperModel('large-v3-turbo',device='cpu',compute_type='int8')
for n,mo,v in E:
    C['style']=N; g=voix.Gemini(C,v); ms=[mo] if mo else g.modeles; x=None
    for m in ms:
        try: x,sr=g._appel(m,' '.join(T)); break
        except Exception as e:
            b=getattr(e,'read',lambda:b'')(); print(n,m,str(e)[:100],b[:300]); time.sleep(25)
    if x is None: continue
    subprocess.run(['ffmpeg','-v','error','-y','-f','f32le','-ar',str(sr),'-ac','1','-i','-','-c:a','flac',f'res/{n}.flac'],input=np.asarray(x,np.float32).tobytes(),check=True)
    y=resample_poly(x,16000,sr).astype(np.float32); y/=abs(y).max()+1e-6
    S,_=M.transcribe(y,language='fr',word_timestamps=True,beam_size=5,condition_on_previous_text=False)
    W=[(float(a.start),float(a.end),a.word) for q in S for a in q.words]; json.dump({'modele':m,'duree':len(x)/sr,'mots':W},open(f'res/{n}.json','w'),ensure_ascii=False); print(n,m,len(x)/sr,len(W)); time.sleep(20)
