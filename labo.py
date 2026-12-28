import subprocess, sys, time, os
from pathlib import Path
H=Path.home(); O=H/'sortie'; O.mkdir(exist_ok=True); n=int(sys.argv[1]); log=[]
def img(nom,p,ref=None,L=576,HH=1024,seed=7,pas=4):
    c=[str(H/'sd/sd-cli'),'--diffusion-model',str(H/'modeles/klein.gguf'),'--vae',str(H/'modeles/vae.safetensors'),'--llm',str(H/'modeles/qwen.gguf'),'-p',p,'--cfg-scale','1.0','--steps',str(pas),'--sampling-method','euler','-W',str(L),'-H',str(HH),'-s',str(seed),'-o',str(O/(nom+'.png')),'-t','4','--diffusion-fa']
    if ref: c+=['-r',str(O/(ref+'.png'))]
    t=time.time(); r=subprocess.run(c,capture_output=True,text=True); log.append(f'{nom} {time.time()-t:.0f}s code {r.returncode}'); print(log[-1],flush=True)
    if r.returncode or not (O/(nom+'.png')).exists(): print((r.stdout+r.stderr)[-3000:])
    else: print('\n'.join(l for l in (r.stdout+r.stderr).splitlines() if 'taking' in l or 'completed' in l)[-1500:])
S=[ "Cinematic horror film still, 35mm film grain, deep blacks, low-key lighting, muted desaturated colors, 1970s, vertical composition. ",
    "Dark painterly concept art, realistic digital painting for a horror graphic novel, heavy shadows, thick atmosphere, muted teal and amber palette, 1970s, vertical composition. ",
    "High-end realistic 3D animated horror film still, detailed skin and cloth, volumetric light, deep shadows, 1970s, vertical composition. ",
    "Ink and wash black and white horror illustration with a single blood red accent, scratchy cross-hatching, deep blacks, vertical composition. "][n]
img(f's{n}_cave',S+"A man in a brown wool shirt seen from behind, holding a flashlight, slowly walking down old wooden stairs into a pitch-black dirt-floored cellar with stone walls. The flashlight beam cuts through dust. At the far end of the cellar, barely visible at the edge of the light, a tall thin pale woman in a rotten dress stands perfectly still, facing him.")
img(f's{n}_visage',S+"Extreme close-up of a possessed woman's face in darkness, sunken eyes with clouded white irises, cracked grey skin, wet black hair stuck on her face, mouth slightly too wide, lit from below by a candle, staring straight at the viewer.")
img(f's{n}_vide',S+"An empty old farmhouse bedroom at night, iron bed with a white blanket, a door slightly open onto a completely black hallway, moonlight through a window.")
img(f's{n}_apparition',"Keep the exact same room, camera and lighting. Add a tall thin pale woman with long black hair hanging over her face, standing in the dark doorway, half hidden in shadow.",ref=f's{n}_vide')
(O/f'log{n}.txt').write_text('\n'.join(log))
