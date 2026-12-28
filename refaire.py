import json,sys,glob
from pathlib import Path
from robot import illustre as I
x=json.load(open('refaire.json'))[int(sys.argv[1])]; h=json.load(open(glob.glob(f"histoires/{x['h']}*.json")[0])); S=Path.home()/'sortie'; S.mkdir(exist_ok=True)
I.dessiner(x['s'],I.prompt(h,x['p']),S,x['g'])
