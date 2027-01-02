import json,glob,os,collections
def rows(p):
    for l in open(p,errors='replace'):
        r=l.rstrip('\n').split('\t')
        if len(r)>3: yield float(r[1]),r[2:]
def parse(s): return {int(a):int(b) for a,b in (x.split(':') for x in s.split(',') if x)}
for d in sorted(glob.glob('B:/openbc/farm/run04b/*-client')):
    n=os.path.basename(d); A=list(rows(d+'/alpha.log')); steps=json.load(open(d+'/steps.json'))
    knock=next(s for s in steps if s['what']=='knock Beta')
    logs={g:list(rows(d+'/%s.log'%g)) for g in ('alpha','beta3') if os.path.exists(d+'/%s.log'%g)}
    over={}; sc={}
    for g,L in logs.items():
        t=next((t for t,f in L if f[:2]==['state','round over']),None); over[g]=t
        after=t is not None and any(f[:2]==['state','flying'] and u>t for u,f in L)
        v=[f for u,f in L if f[0]=='scores' and t and u<t+3]
        sc[g]=(v[-1][1:] if v else None, after)
    # ships: newest per player block, 9-13 s after each new round and after Beta flies
    B=[list(rows(p)) for p in (d+'/beta2.log',d+'/beta3.log') if os.path.exists(p)]
    def win(L,a,b): return {int(f[2]) for t,f in L if a<t<=b and f[0]=='ship' and len(f)>12 and f[12]!='1'}
    def newest(S):
        m={}
        for x in S: m[(x+1)>>18]=max(m.get((x+1)>>18,0),x)
        return m
    checks=bad=0
    times=[(next(t for t,f in L if f[:2]==['state','flying']),L) for L in B]
    rs=next(s for s in steps if s['what']=='restart')
    times.append((next((t for t,f in A if f[:2]==['state','flying'] and t>rs['began']),None),B[-1]))
    for F,L in times:
        if not F: checks+=1; bad+=1; continue
        a,b=win(A,F+9,F+13),win(L,F+9,F+13); aa,bb=win(A,F+7,F+15),win(L,F+7,F+15)
        na,nb=newest(a),newest(b); checks+=1
        if any(not(na.get(k)==nb.get(k) or (na.get(k) in bb and nb.get(k) in aa)) for k in set(na)|set(nb)): bad+=1
    dead=sum(1 for t,f in A if f[:2]==['state','dead'] and over['alpha'] and t<over['alpha'])
    s=sc['alpha'][0]
    deaths=parse(s[1].split()[0]) if s and s[1:] else None
    def norm(v): return [ {k:x for k,x in parse(p.rstrip(':')).items() if x} if not p.endswith(':') else None for p in v[:3]]
    def full(v):
        out=[]
        for part in v[0].split()[:3]:
            m={}
            for item in part.split(','):
                k,_,x=item.partition(':')
                if k and x and int(x): m[int(k)]=int(x)
            out.append(m)
        return out
    x,y=full(sc['alpha'][0]),full(sc['beta3'][0]); same=x==y
    if not same: print('     differ', [sorted(set(a.items())^set(b.items())) for a,b in zip(x,y)])
    print(n[:4],'ours' if '-ours-' in n else 'stock','knock',knock['got in'],[x[1] for x in knock['heard']][-2:],
      'ships %d/%d bad'%(bad,checks),'over',[bool(over[g]) for g in over],'flying after',[sc[g][1] for g in sc],'scores same',same,'alpha died',dead)
    print('      alpha deaths scored',x[1].get(2),'own slot')
