import sys,json,os,re,glob,collections
sys.path.insert(0,'tools'); import wire_view
def wire(path):
    seq={}; wraps=collections.Counter(); n=collections.Counter()
    for l in open(path):
        t,way,peer,hexa=l.rstrip('\n').split('\t')
        b=wire_view.decrypt(bytes.fromhex(hexa)); i=2
        for _ in range(b[1] if len(b)>1 else 0):
            if i+1>=len(b): break
            kind=b[i]
            if kind==0x32:
                if i+2>=len(b): break
                flags=b[i+2]; length=b[i+1]|((flags&0x1f)<<8)
                if flags&0x80 and i+4<len(b):
                    s=b[i+3]|(b[i+4]<<8); k=(way,peer.rsplit(':',1)[0]); n[k]+=1
                    if k not in seq: seq[k]=s
                    elif 0<(s-seq[k])%65536<30000:      # a newer number; a repeat is behind
                        if s<seq[k]: wraps[k]+=1
                        seq[k]=s
                i+=max(length,3)
            elif kind==0x01:
                if i+3>=len(b): break
                i+=4 if not (b[i+3]&1) else 5
            else:
                i+=max(b[i+1],2)
    for k in sorted(n):
        print('     %s %s: numbered game messages seen %d, went past 65535 %d times, ends at %d'%(k[0],k[1],n[k],wraps[k],seq[k]))
for d in sorted(glob.glob(sys.argv[1]+'/*-client')):
    r=json.load(open(d+'/run.json'))
    print('==',os.path.basename(d),{k:r.get(k) for k in('games crashed','games hung','server stopped','server ended','openbc_build')},'hang file',os.path.exists(d+'/hang.txt'))
    print('   steps',[(x['what'],x.get('answer')) for x in json.load(open(d+'/steps.json'))])
    for game in ('alpha','beta'):
        heard={};sent=0;states=collections.Counter();players=[];ships=[]
        if not os.path.exists(d+'/%s.log'%game): print('   ',game,'no log'); continue
        for l in open(d+'/%s.log'%game,errors='replace'):
            f=l.rstrip('\n').split('\t')
            if len(f)<4: continue
            if f[2]=='heard': heard[f[3]]=f[4:9]
            elif f[2]=='streamed': sent=int(f[3])
            elif f[2]=='error': states[f[3]]+=1
            elif f[2]=='players' and (not players or players[-1]!=f[3]): players.append(f[3])
            elif f[2]=='ship' and len(f)>4:
                if f[3:5] not in ships: ships.append(f[3:5])
        print('   ',game,'sent',sent,'heard [count,last,missing,late,twice]',heard,'errors',dict(states))
        print('       player lists in order',players[-4:],'ships seen',ships[-6:])
    wire(d+'/wire.tsv')
