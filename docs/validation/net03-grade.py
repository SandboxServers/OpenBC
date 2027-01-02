import json,glob,os,collections,statistics
def rows(p):
    for l in open(p,errors='replace'):
        r=l.rstrip('\n').split('\t')
        if len(r)>3: yield float(r[1]),r[2:]
def ships(p):
    L=[]; fly=[]
    for t,f in rows(p):
        if f[0]=='ship' and len(f)>12 and f[12]!='1': L.append((t,f[2]))
        elif f[0]=='state' and f[1]=='flying': fly.append(t)
    return L,fly
def during(L,a,b): return collections.Counter(s for t,s in L if a<t<=b)
def line(d):
    sent=collections.defaultdict(collections.deque); n=0
    for l in open(d+'/wire.tsv'):
        t,w,p,x=l.rstrip('\n').split('\t'); sent[w,p,x].append(float(t)); n+=1
    dl=[]
    for l in open(d+'/wire.tsv.delivered'):
        t,w,p,x=l.rstrip('\n').split('\t')
        q=sent[w,p,x]
        if q: dl.append((float(t)-q.popleft())*1000)
    lost=sum(len(q) for q in sent.values()); dl.sort()
    return (dl[len(dl)//100],statistics.median(dl),dl[-len(dl)//100-1]),100*lost/n
res=collections.defaultdict(lambda:{'checks':0,'bad':[],'time':[],'never':0,'each':[],'line':[],'newbad':[],'ga':[],'gb':[]})
for d in sorted(glob.glob('B:/openbc/farm/net03c/m*-client')):
    n=os.path.basename(d); k=(n[1],'ours' if '-ours-' in n else 'stock'); r=res[k]
    A,afly=ships(d+'/alpha.log')
    B=[ships(d+'/beta%s.log'%s) for s in ('','2','3','4')]
    steps=json.load(open(d+'/steps.json'))
    events=[('join%d'%i,b[1][0],b[0]) for i,b in enumerate(B) if b[1]]
    joins=iter(range(4)); cur=None
    for s in steps:
        w=s['what']
        if w in('join Beta','return Beta'): cur=next(joins)
        elif w=='leave Beta': cur=None
        elif w=='restart' and cur is not None:
            f=next((t for t in afly if t>s['began']),None)
            if f: events.append(('round',f,B[cur][0]))
    r['line'].append(line(d))
    for what,F,BL in events:
        stable=lambda L,a,b:{s for s,c in during(L,a,b).items() if c>=(b-a)-1.5}
        a=stable(A,F+9,F+13); b=stable(BL,F+9,F+13)
        anya=set(during(A,F+7,F+15)); anyb=set(during(BL,F+7,F+15))
        miss=(a-anyb)|(b-anya); r['checks']+=1
        def newest(S):
            m={}
            for x in S:
                k=(int(x)+1)>>18; m[k]=max(m.get(k,0),int(x))
            return m
        na,nb=newest(a),newest(b)
        wrong=[k for k in set(na)|set(nb) if not (na.get(k)==nb.get(k) or (str(na.get(k)) in anyb and str(nb.get(k)) in anya))]
        if wrong or not a: r['newbad'].append((n[:3],what,len(wrong),len(na),len(nb)))
        r['ga'].append(len(a)-len(na)); r['gb'].append(len(b)-len(nb))
        if miss or not a: r['bad'].append((n[:3],what,sorted(miss),len(a),len(b)))
        if what.startswith('join'):
            m={}
            for x in stable(A,F-3,F)&stable(A,F+9,F+13): m[(int(x)+1)>>18]=max(m.get((int(x)+1)>>18,0),int(x))
            first={}
            for t,s in BL:
                if t>F-5 and s not in first: first[s]=t
            need=[str(v) for v in m.values()]
            got=[max(0.0,first[s]-F) if s in first else 99 for s in need]
            for g in got:
                if g<30: r['each'].append(g)
                else: r['never']+=1
            if got and max(got)<30: r['time'].append(max(got))
for k in sorted(res):
    r=res[k]; t=r['time']
    print(k,'checks',r['checks'],'incomplete',len(r['bad']),'whole world after joining: med %.2f max %.2f in %d joins; ships %d, not within 30 s %d, over 2 s %d'%(statistics.median(t),max(t),len(t),len(r['each']),r['never'],sum(x>2 for x in r['each'])))
    print('    line p1/med/p99 ms %s loss %% %.1f-%.1f'%(tuple(round(statistics.median(x[0][i] for x in r['line'])) for i in range(3)),min(x[1] for x in r['line']),max(x[1] for x in r['line'])))
    print('    newest ship of each player wrong in',len(r['newbad']),r['newbad'][:6])
    print('    old ships listed beside them: staying game mean %.1f, joiner mean %.1f'%(statistics.mean(r['ga']),statistics.mean(r['gb'])))
