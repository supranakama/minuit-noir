import json,os,sys,shutil,glob,subprocess
from pathlib import Path
from robot import illustre as I
n=int(sys.argv[1]); L=[l.split() for l in open('refaire.txt')][n:n+1]; S=Path.home()/'sortie'; S.mkdir(exist_ok=True); os.system('git fetch -q origin labo-images-1 && mkdir -p /tmp/b && git archive FETCH_HEAD | tar x -C /tmp/b')
h=json.load(open(sorted(glob.glob('histoires/*.json'))[0])); T={x[0]:x for g in I.lots(h) for x in g}
for l in L:
    for f in l[:1]:
        _,p,r=T[f]
        if r and not (S/f'{r}.png').exists(): shutil.copy(f'/tmp/b/res/{r}.png',S/f'{r}.png'); ext=r
        else: ext=None
        I.dessiner(l[2],p,S,int(l[1]),r)
        if ext: (S/f'{ext}.png').unlink()
