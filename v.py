import json,glob,time,numpy as np
from pathlib import Path
from robot import voix as V
C=json.load(open('config.json'))['voix']; Path('res').mkdir(exist_ok=True)
for f in sorted(glob.glob('histoires/e*.json'))[1:]:
    h=json.load(open(f)); n=Path(f).stem[:4]
    for k in range(3):
        try:
            x=V.traiter(*V.gemini([p['dit'] for p in h['plans']],C),1.0); E=V.ecouter(x,''); V.caler(h['plans'],E,x)
            np.savez_compressed(f'res/{n}.npz',x=(x*32000).astype(np.int16)); json.dump([(float(a),float(b),c) for a,b,c in E],open(f'res/{n}.json','w'),ensure_ascii=False); print(n,'ok',len(x)/V.SR); break
        except Exception as e: print(n,str(e)[:200])
    time.sleep(15)
