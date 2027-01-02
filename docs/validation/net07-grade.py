import json,glob,os,re
for d in sorted(glob.glob('B:/openbc/farm/net07/y*-client')):
    n=os.path.basename(d); r=json.load(open(d+'/run.json')); s=json.load(open(d+'/steps.json')); T=s[0]['began']
    L=[l.rstrip('\n').split('\t') for l in open(d+'/alpha.log',errors='replace')]; L=[(float(x[1]),x[2:]) for x in L if len(x)>3]
    seq=[];prev=None
    for t,f in L:
        if f[0]=='players':
            k=len([1 for x in f[1].split(',') if ':Bot' in x])
            if k!=prev: seq.append((round((t-T)/60),k)); prev=k
    waves=[]
    for m,k in seq:
        if k and (not waves or waves[-1][2] is not None): waves.append([m,k,None])
        elif k: waves[-1][1]=max(waves[-1][1],k)
        elif waves and waves[-1][2] is None: waves[-1][2]=m
    ships_between=[]
    for m in (20,45,70,95):
        S={f[1] for t,f in L if f[0]=='ship' and m*60<t-T<m*60+20}
        ships_between.append(sorted(S))
    stops=[(x['what'],round((x['began']-T)/60)) for x in s if x.get('answer')=='no answer']
    print(n[:4],'ours' if '-ours-' in n else 'stock','crash',r.get('games crashed'),'waves',[tuple(w) for w in waves],'no answer',stops)
    print('     listed between waves:',ships_between)
    if os.path.exists(d+'/server_memory.tsv'):
        M=[l.split() for l in open(d+'/server_memory.tsv')]
        at=lambda m: next((round(int(x[2])/1048576,1) for x in M if abs((float(x[0])-T)/60-m)<1.1),None)
        E=[l.split(']',2)[-1].strip()[:90] for l in open(d+'/server.log',errors='replace') if '[ERROR]' in l]
        print('     private MiB in the empty stretches after waves 1-4:',[at(m) for m in (20,45,70,95)],'errors',E,'stopped', 'Server stopped' in open(d+'/server.log',errors='replace').read()[-3000:])
