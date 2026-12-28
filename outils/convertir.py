"""texte compact -> json : dit # mv fx.. # sons # image (ou =id) # alt@mot@neuf # id"""
import sys,json
from pathlib import Path
for f in sys.argv[1:]:
    h={'persos':{}}; P=[]; corps=False
    for l in Path(f).read_text().splitlines():
        l=l.strip()
        if not l: continue
        if l=='---': corps=True; continue
        if not corps:
            k,v=l.split(':',1); k=k.strip(); v=v.strip()
            if k.startswith('p.'): h['persos'][k[2:]]=v
            else: h[k]=v
            continue
        c=[x.strip() for x in l.split('#')]+['']*6; m=c[1].split(); p={'dit':c[0]}
        if c[3].startswith('='): p['base']=c[3][1:]
        else: p['image']=c[3]
        p['mv']=m[0]; 
        if m[1:]: p['fx']=m[1:]
        if c[2]: p['sons']=c[2].split()
        if c[4]:
            a=[x.strip() for x in c[4].split('@')]; p['alt']=a[0]; p['au']=a[1]
            if len(a)>2: p['alt_neuf']=True
        if c[5]: p['id']=c[5]
        P.append(p)
    h['legende']=h.get('legende','').replace('\\n','\n') or h['titre']; h['tags']=h.get('tags','').replace('+','#'); h['plans']=P; Path(__file__).resolve().parent.parent.joinpath('histoires', Path(f).stem+'.json').write_text(json.dumps(h,ensure_ascii=False,indent=1))
