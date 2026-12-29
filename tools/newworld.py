# newworld.py FOLDER (a mehcraft-game folder of a TEST copy: its worlds are deleted!): keep only the land around the player, everything further away has to be invented while walking
import sys,os,glob,gzip,struct,re,shutil,subprocess
D=sys.argv[1]; R=int(os.environ.get('KEEP','5')); S=D+'/game/run/saves'
shutil.rmtree(S,ignore_errors=True); os.makedirs(S); subprocess.check_call(['tar','xzf',D+'/world.tgz','-C',S])
W=S+'/Demo_World'; pos=None
for f in glob.glob(W+'/players/**/*.dat',recursive=True)+[W+'/level.dat']:
    b=open(f,'rb').read(); b=gzip.decompress(b) if b[:2]==b'\x1f\x8b' else b
    i=b.find(b'\x09\x00\x03Pos\x06\x00\x00\x00\x03')
    if i>=0: pos=struct.unpack('>3d',b[i+11:i+35]); break
if not pos: pos=(float(os.environ.get('PX',0)),0,float(os.environ.get('PZ',0))); print('no player position, using',pos)
cx,cz=int(pos[0]//16),int(pos[2]//16); print('player',pos,'chunk',cx,cz); k=g=0
for f in glob.glob(W+'/dimensions/minecraft/overworld/*/r.*.mca'):
    rx,rz=map(int,re.search(r'r\.(-?\d+)\.(-?\d+)\.mca',f).groups()); h=open(f,'r+b')
    for i in range(1024):
        x,z=rx*32+i%32,rz*32+i//32
        h.seek(i*4); e=h.read(4)
        if e!=b'\0\0\0\0':
            if max(abs(x-cx),abs(z-cz))>R: h.seek(i*4); h.write(b'\0\0\0\0'); g+=1
            else: k+=1
    h.close()
print('kept',k,'removed',g)
