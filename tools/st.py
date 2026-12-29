import sys,re,collections
f,who,mn=sys.argv[1],sys.argv[2],float(sys.argv[3]); L=open(f,errors='replace').read().split('\n')
i0=max(i for i,l in enumerate(L) if 'joined the game' in l); cur=None;st=[];inc=collections.Counter();top=collections.Counter();n=0
def fl():
    global n
    if cur and st and cur.startswith(who):
        n+=1; top[st[0]]+=1
        for x in set(st): inc[x]+=1
for l in L[i0:]:
    m=re.match(r'"([^"]+)"',l)
    if m: fl();cur=m[1];st=[]
    elif l.strip().startswith('at '): st.append(re.sub(r'\(.*','',l.strip()[3:]).split('/')[-1])
fl(); print(n)
for x,v in inc.most_common(300):
    if v>=n*mn and not re.match(r'java\.|jdk\.|0x',x): print(f'{100*v//n}% {x}')
print('TOP',[(a.split('.',2)[-1],b) for a,b in top.most_common(14)])
