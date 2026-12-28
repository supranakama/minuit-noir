import json,subprocess,time,glob,numpy as np
from pathlib import Path
from robot import voix as V, video
h=json.load(open(sorted(glob.glob('histoires/*.json'))[0])); S=Path('sorties'); S.mkdir(exist_ok=True); t=time.time()
raw=np.frombuffer(subprocess.run('ffmpeg -v error -i voix.ogg -f f32le -ac 1 -ar 24000 -',shell=True,capture_output=True,check=True).stdout,np.float32)
x=V.traiter(raw,24000,1.07); E=V.ecouter(x,''); print('voix',time.time()-t,len(x)/V.SR)
np.save(S/'voix.npy',(x*32000).astype(np.int16)); json.dump([(float(a),float(b),c) for a,b,c in E],open(S/'mots.json','w'),ensure_ascii=False)
D=video.profondeurs(sorted(Path('/tmp/res').resolve().glob('[0-9]*.png'))); print('profondeur',time.time()-t)
np.savez_compressed(S/'prof.npz',**{k.stem:v.astype(np.float16) for k,v in D.items()})
video.monter(h,'/tmp/res',S/'film.mp4',x,E,D); print('film',time.time()-t)
