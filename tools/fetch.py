import json,os,sys,hashlib,urllib.request,concurrent.futures as cf
G=sys.argv[1]; v=json.load(open(G+'/v.json'))
def get(j):
    u,p,s=j
    if os.path.exists(p) and hashlib.sha1(open(p,'rb').read()).hexdigest()==s: return
    os.makedirs(os.path.dirname(p),exist_ok=True)
    for i in range(4):
        try:
            d=urllib.request.urlopen(u,timeout=60).read()
            if hashlib.sha1(d).hexdigest()==s: open(p,'wb').write(d); return
            e='bad sha1'
        except Exception as x: e=str(x)
    return u+' '+e
def allowed(l):
    r=l.get('rules'); 
    if not r: return True
    ok=False
    for x in r:
        o=x.get('os',{})
        if o.get('name','linux')=='linux' and 'arch' not in o: ok=x['action']=='allow'
    return ok
jobs=[];cp=[]
for l in v['libraries']:
    a=l.get('downloads',{}).get('artifact')
    if a and allowed(l):
        p=G+'/libraries/'+a['path']; jobs.append((a['url'],p,a['sha1'])); cp.append(p)
c=v['downloads']['client']; jobs.append((c['url'],G+'/client.jar',c['sha1'])); cp.append(G+'/client.jar')
ai=v['assetIndex']; ip=G+'/assets/indexes/'+ai['id']+'.json'
print(get((ai['url'],ip,ai['sha1'])) or 'index ok')
big=0
for n,o in json.load(open(ip))['objects'].items():
    h=o['hash']; 
    if n.endswith('.ogg'): big+=o['size']; continue
    jobs.append(('https://resources.download.minecraft.net/%s/%s'%(h[:2],h),G+'/assets/objects/%s/%s'%(h[:2],h),h))
open(G+'/cp.txt','w').write(':'.join(cp))
with cf.ThreadPoolExecutor(6) as ex: bad=[r for r in ex.map(get,jobs) if r]
print(len(jobs),'files,',len(bad),'failed; skipped sound MB',big//2**20); print('\n'.join(bad[:8]))
