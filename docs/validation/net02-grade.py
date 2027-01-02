import sys,glob,os,json,collections,statistics,bisect
import os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','tools')); import wire_view
def rows(p):
    for l in open(p,errors='replace'):
        r=l.rstrip('\n').split('\t')
        if len(r)>3: yield float(r[1]),r[2:]
res=collections.defaultdict(lambda: collections.defaultdict(list))
for d in sorted(glob.glob('B:/openbc/farm/net02/p*-client')):
    n=os.path.basename(d); k=('line' if n[1]=='A' else 'clean', 'ours' if '-ours-' in n else 'stock'); r=res[k]
    sent=[l.rstrip('\n').split('\t') for l in open(d+'/wire.tsv')]; got=[l.rstrip('\n').split('\t') for l in open(d+'/wire.tsv.delivered')]
    wait=collections.defaultdict(collections.deque); dl=[]; extra=0
    for t,w,p,x in sent: wait[w,p,x].append(float(t))
    for t,w,p,x in got:
        q=wait[w,p,x]
        if q: dl.append((float(t)-q.popleft())*1000)
        else: extra+=1
    lost=sorted(t for q in wait.values() for t in q); dl.sort()
    r['line'].append((dl[len(dl)//100],statistics.median(dl),dl[-len(dl)//100-1],100*len(lost)/len(sent),100*extra/len(sent)))
    times=sorted(float(x[0]) for x in got); cut=(0,0,0)
    for a,b in zip(times,times[1:]):
        if b-a>max(3,cut[0]) and bisect.bisect_left(lost,b)-bisect.bisect_right(lost,a)>20: cut=(b-a,a,b)
    near=lambda t: cut[1] and cut[1]-1<t<cut[2]+10
    L={g:list(rows(d+'/%s.log'%g)) for g in ('alpha','beta')}
    for g in L:
        s=[f for t,f in L[g] if f[0]=='scores'][-1][1]; r['score'].append(' '.join(s.split()[:2]))
        r['end'].append([f[1] for t,f in L[g] if f[0]=='state'][-1])
    for v,o in (('alpha','beta'),('beta','alpha')):
        news=[t for t,f in L[o] if f[:2]==['message','54']]
        dead=[t for t,f in L[v] if f[:2]==['state','dead']]; r['deaths'].append(len(dead))
        for t in dead:
            u=next((x for x in news if t-10<x<t+25),None)
            if u is None: r['unseen'].append(n[:4])
            else: r['death near' if near(t) else 'death'].append(u-t)
        name=v.title(); mine={}; theirs={}
        for t,f in L[v]:
            if f[0]=='ship' and f[1]==name: mine.setdefault(f[2],t)
        for t,f in L[o]:
            if f[0]=='ship' and f[1]==name: theirs.setdefault(f[2],t)
        for j,(i,t) in enumerate(sorted(mine.items(),key=lambda x:x[1])):
            if j==0: continue
            if i not in theirs: r['unseen'].append(n[:4]+'ship')
            else: r['ship near' if near(t) else 'ship'].append(theirs[i]-t)
    first={}; second={}
    for t,w,a,rel,b in wire_view.messages(d+'/wire.tsv'):
        if w=='S>C' and rel:
            key=(a,b)
            if key not in first: first[key]=t
            elif key not in second and 0.05<t-first[key]<10: second[key]=t-first[key]
    r['retry']+=list(second.values())
    r['hang'].append(os.path.exists(d+'/hang.txt'))
    r['crash'].append(json.load(open(d+'/run.json')).get('games crashed'))
def f(v): return '-' if not v else 'med %.2f max %.2f n=%d'%(statistics.median(v),max(v),len(v))
for k in sorted(res):
    r=res[k]; print(k,'runs',len(r['line']),'deaths',sum(r['deaths']),'unseen',r['unseen'],'scores',collections.Counter(r['score']),'end',collections.Counter(r['end']),'hang',sum(r['hang']),'crash',r['crash'])
    print('    line p1/med/p99 ms',[round(statistics.median(x[i] for x in r['line'])) for i in range(3)],'lost %% %.1f-%.1f doubled %% %.1f-%.1f'%(min(x[3] for x in r['line']),max(x[3] for x in r['line']),min(x[4] for x in r['line']),max(x[4] for x in r['line'])))
    for m in ('death','ship','death near','ship near','retry'): print('    ',m,f(r[m]))
