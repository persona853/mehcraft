# Downloads Minecraft Java 26.4.1 straight from Mojang's servers and checks every file. Safe to run again.
import json,os,sys,hashlib,urllib.request,concurrent.futures as cf
G=sys.argv[1]; VU='https://piston-meta.mojang.com/v1/packages/2e78ccd27d8b41f8450ba452a9d47689ee544578/26.4.1.json'
sha=lambda p: hashlib.sha1(open(p,'rb').read()).hexdigest()
def get(j):
    u,p,s=j
    if os.path.exists(p) and sha(p)==s: return
    os.makedirs(os.path.dirname(p),exist_ok=True); e=''
    for i in range(5):
        try:
            d=urllib.request.urlopen(u,timeout=60).read()
            if hashlib.sha1(d).hexdigest()==s:
                with open(p+'.part','wb') as f: f.write(d); f.flush(); os.fsync(f.fileno())
                os.replace(p+'.part',p); return
            e='wrong checksum'
        except Exception as x: e=str(x)
    return u+' '+e
def allowed(l):
    r=l.get('rules')
    if not r: return True
    ok=False
    for x in r:
        o=x.get('os',{})
        if o.get('name','linux')=='linux' and 'arch' not in o: ok=x['action']=='allow'
    return ok
b=get((VU,G+'/26.4.1.json',VU.split('/')[-2]))
if b: sys.exit('Could not reach Mojang: '+b)
v=json.load(open(G+'/26.4.1.json')); jobs=[]; cp=[]
for l in v['libraries']:
    a=l.get('downloads',{}).get('artifact')
    if not a or not allowed(l) or ('lwjgl' in l['name'] and 'natives' in l['name']): continue
    p='libraries/'+a['path']; jobs.append((a['url'],G+'/'+p,a['sha1'])); cp.append(p)
c=v['downloads']['client']; jobs.append((c['url'],G+'/client.jar',c['sha1'])); cp.append('client-meh.jar')
ai=v['assetIndex']; ip=G+'/assets/indexes/'+ai['id']+'.json'
b=get((ai['url'],ip,ai['sha1']))
if b: sys.exit(b)
for n,o in json.load(open(ip))['objects'].items():
    if n.endswith('.ogg'): continue   # sounds are 366 MB and Meh stays silent
    h=o['hash']; jobs.append(('https://resources.download.minecraft.net/%s/%s'%(h[:2],h),G+'/assets/objects/%s/%s'%(h[:2],h),h))
bad=[]
with cf.ThreadPoolExecutor(3) as ex:
    for i,r in enumerate(ex.map(get,jobs),1):
        if r: bad.append(r)
        print('\r  file %d of %d '%(i,len(jobs)),end='',flush=True)
print()
if bad: print('\n'.join(bad[:5])); sys.exit('%d files failed, just run start.sh again'%len(bad))
open(G+'/cp.txt','w').write(':'.join(cp))
