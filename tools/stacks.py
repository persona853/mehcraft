import sys,re,collections
f,a,b=sys.argv[1],float(sys.argv[2]),float(sys.argv[3]); depth=int(sys.argv[4]) if len(sys.argv)>4 else 14
tot=collections.Counter(); inc=collections.Counter(); cur=None; st=[]; n=0
def fl():
    global cur,st
    if cur and st and not any(x in st[0] for x in('Unsafe.park','Object.wait','epollWait','sleep0','poll0')):
        tot[cur]+=1
        for x in dict.fromkeys(st): inc[(cur,x)]+=1
    cur=None; st=[]
for l in open(f,errors='replace'):
    t=float(l[:7] or 0); 
    if not a<=t<=b: continue
    s=l[8:].rstrip()
    if s.startswith('['): continue
    m=re.match(r'"([^"]+)"',s)
    if m: fl(); cur=re.sub(r'\d+$','',m[1])
    elif cur and s.strip().startswith('at '): st.append(re.sub(r'\(.*','',s.strip()[3:]).split('/')[-1])
    elif s.startswith('Full thread'): fl()
print(tot.most_common(6))
for (c,x),v in inc.most_common(400):
    if v>=max(2,tot[c]*.08) and tot[c]>5 and not x.startswith(('java.','jdk.')): print(v,c,x)
