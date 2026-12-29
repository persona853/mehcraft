# instructions and memory misses for ONE picture of land, on a simulated Pentium M cache
for n in 1 3; do valgrind --tool=callgrind --cache-sim=yes --I1=32768,8,64 --D1=32768,8,64 --LL=524288,8,64 --callgrind-out-file=/tmp/cgo$n /tmp/bench $n >/dev/null 2>&1; callgrind_annotate --auto=no --show=Ir,DLmr,DLmw /tmp/cgo$n 2>/dev/null | command grep -E ":(face|fSolid|fHoles|scene|shape4|fogAt|quick|quickScene|cellOut|rough|qSolid|qSolidF|qHoles|qHolesF|sorted|shapeOf)" > /tmp/cga$n; done
python3 - <<'P'
import re
def r(n):
    d={}
    for l in open(f'/tmp/cga{n}'):
        v=re.findall(r'([\d,]+|\.) \([ \d.]+%\)|(?<= )\.(?= )',l); nums=[int(x.replace(',','')) for x in re.findall(r'(?<![\d.])([\d,]{1,})(?= \()',l)]; name=re.search(r':(\w+)',l)[1]; o=d.setdefault(name,[0,0,0])
        for i,x in enumerate(nums[:3]): o[i]+=x
    return d
a,b=r(1),r(3); t=[0,0,0]
for k in b:
    x=[(q-p)//2 for p,q in zip(a.get(k,[0]*3),b[k])]; t=[i+j for i,j in zip(t,x)]; print(k,'instr %.2fM  misses %d'%(x[0]/1e6,x[1]+x[2]))
print('TOTAL instr %.2fM misses %d'%(t[0]/1e6,t[1]+t[2]),' guess on Meh: %.0f ms'%(t[0]/0.75/900e3+(t[1]+t[2])*1.3e-4))
P
