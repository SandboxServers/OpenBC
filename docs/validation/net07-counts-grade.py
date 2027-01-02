import json,glob,os,re
for d in sorted(glob.glob('B:/openbc/farm/net07b/sn*-client')):
    r=json.load(open(d+'/run.json')); T=json.load(open(d+'/steps.json'))[0]['began']
    log=open(d+'/server.log',errors='replace').read()
    held=[tuple(int(x) for x in m) for m in re.findall(r'^\[(\d+):(\d+):(\d+)\.\d+\].*Held: (\d+) slots in use, (\d+) ships, (\d+) messages waiting for an ACK \((\d+) bytes, most for one (\d+)\), (\d+) torpedoes',log,re.M)]
    tick=[tuple(int(x) for x in m) for m in re.findall(r'Last minute: (\d+) ticks,.*?(\d+) over 33 ms,.*?99% under (\d+)',log)]
    M=[l.split() for l in open(d+'/server_memory.tsv')]
    t0=float(M[0][0])
    low=min((h[3],h[4]) for h in held)
    empty=[]  # runs of minutes with the low count
    for i,h in enumerate(held):
        if (h[3],h[4])==low:
            if empty and empty[-1][-1]==i-1: empty[-1].append(i)
            else: empty.append([i])
    seq=[]
    for h in held:
        k=(h[3],h[4])
        if seq and seq[-1][0]==k: seq[-1][1]+=1
        else: seq.append([k,1])
    print(os.path.basename(d),'crash',r['games crashed'],'server stopped',r['server stopped'],r['server ended'],'clean','Server stopped' in log[-3000:],'errors',log.count('[ERROR]'))
    print(' (slots,ships)xminutes',[(k,n) for k,n in seq])
    for e in empty:
        mins=[i+1 for i in e]
        hs=[int(x[3]) for x in M if e[0]+1<=(float(x[0])-t0)/60<=e[-1]+1]
        print('  empty min %d-%d: waiting end %d max %d, torpedoes end %d, handles %s-%s, p99 %s, priv MiB %.1f'%(mins[0],mins[-1],held[e[-1]][5],max(held[i][5] for i in e),held[e[-1]][8],min(hs,default=None),max(hs,default=None),sorted(tick[i][2] for i in e)[len(e)//2],
              int([x for x in M if (float(x[0])-t0)/60<=e[-1]+1][-1][2])/1048576))
    late=max(t[1]/t[0] for t in tick)
    allh=[int(x[3]) for x in M]
    print(' worst late share %.4f, late ticks total %d, p99 max %d, failed handle readings %d, handle range %d-%d, peak waiting %d, minutes %d'%(late,sum(t[1] for t in tick),max(t[2] for t in tick),sum(h<=0 for h in allh),min(allh),max(allh),max(h[5] for h in held),len(held)))
