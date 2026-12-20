# Skriver mått (bredd, höjd, djup), minsta hörn, antal noder och filstorlek för GLB-filer.
# python3 -I glbbox.py modeller/*.glb
import json,struct,sys,os
for p in sys.argv[1:]:
    d=open(p,'rb').read()
    l=struct.unpack('<I',d[12:16])[0]
    j=json.loads(d[20:20+l])
    mn=[1e9]*3; mx=[-1e9]*3
    for m in j['meshes']:
        for pr in m['primitives']:
            a=j['accessors'][pr['attributes']['POSITION']]
            for i in range(3):
                mn[i]=min(mn[i],a['min'][i]); mx[i]=max(mx[i],a['max'][i])
    print(f"{os.path.basename(p):28s} size {mx[0]-mn[0]:.2f} {mx[1]-mn[1]:.2f} {mx[2]-mn[2]:.2f}  min {mn[0]:.2f} {mn[1]:.2f} {mn[2]:.2f}  nodes {len(j['nodes'])} {len(d)//1024}KB")
