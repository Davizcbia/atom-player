import struct,sys,bisect,re,subprocess,os
d=open(sys.argv[1],'rb').read(); MAP=sys.argv[2] if len(sys.argv)>2 else None
U=lambda f,o:struct.unpack_from('<'+f,d,o)
n,rva=U('II',8); st={}
for i in range(n): t,s,r=U('III',rva+12*i); st[t]=(s,r)
mods=[]; r=st[4][1]
for i in range(U('I',r)[0]):
    o=r+4+108*i; base,size,_,_,nm=U('QIIII',o); l=U('I',nm)[0]; mods.append((base,size,d[nm+4:nm+4+l].decode('utf-16le')))
mods.sort()
mem=[]
if 9 in st:
    r=st[9][1]; c,b=U('QQ',r)
    for i in range(c): a,s=U('QQ',r+16+16*i); mem.append((a,s,b)); b+=s
if 5 in st:
    r=st[5][1]
    for i in range(U('I',r)[0]): a,s,o=U('QII',r+4+16*i); mem.append((a,s,o))
mem.sort(); keys=[m[0] for m in mem]
def rd(a,n=8):
    i=bisect.bisect(keys,a)-1
    if i>=0 and a+n<=mem[i][0]+mem[i][1]: o=mem[i][2]+a-mem[i][0]; return d[o:o+n]
def q(a): b=rd(a); return struct.unpack('<Q',b)[0] if b else 0
def mod(a):
    for b,s,n in mods:
        if b<=a<b+s: return b,n
    return None
class PE:
    def __init__(s,p):
        s.d=open(p,'rb').read(); x=s.d; pe=struct.unpack_from('<I',x,60)[0]; ns=struct.unpack_from('<H',x,pe+6)[0]; os_=struct.unpack_from('<H',x,pe+20)[0]; opt=pe+24
        s.secs=[struct.unpack_from('<IIII',x,opt+os_+40*i+8) for i in range(ns)]; s.dd=[struct.unpack_from('<II',x,opt+112+8*i) for i in range(16)]
        r,sz=s.dd[3]; o=s.off(r); s.rf=[struct.unpack_from('<III',x,o+12*i) for i in range(sz//12)]; s.rk=[f[0] for f in s.rf]; s.ex=[]
        r,sz=s.dd[0]
        if r:
            o=s.off(r); nf,nn,af,an,ao=struct.unpack_from('<IIIII',x,o+20)
            for i in range(nn):
                k=s.off(struct.unpack_from('<I',x,s.off(an)+4*i)[0]); e=x.index(b'\0',k); ordn=struct.unpack_from('<H',x,s.off(ao)+2*i)[0]; s.ex.append((struct.unpack_from('<I',x,s.off(af)+4*ordn)[0],x[k:e].decode()))
            s.ex.sort()
    def off(s,r):
        for vs,va,rs,ro in s.secs:
            if va<=r<va+max(vs,rs): return r-va+ro
        return 0
pes={}
def pe(n):
    if n not in pes:
        try: pes[n]=PE(n)
        except Exception as e: pes[n]=None
    return pes[n]
syms=[]
if MAP:
    for l in open(MAP,errors='ignore'):
        m=re.match(r'\s[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{16})\s',l)
        if m: syms.append((int(m[2],16)-0x140000000,m[1]))
    syms.sort()
def name(a):
    m=mod(a)
    if not m: return hex(a)
    r=a-m[0]; p=pe(m[1]); L=syms if os.path.basename(m[1])=='AtomPlayer.exe' else (p.ex if p else [])
    i=bisect.bisect(L,(r,'~'))-1; return f"{os.path.basename(m[1])}+{r:x}  {L[i][1]}+{r-L[i][0]:x}" if i>=0 else f"{os.path.basename(m[1])}+{r:x}"
def walk(ctx):
    R=list(U('16Q',ctx+0x78)); rip=U('Q',ctx+0xF8)[0] # rax rcx rdx rbx rsp rbp rsi rdi r8..
    for k in range(60):
        yield rip,R[:]
        m=mod(rip)
        if not m: 
            rip=q(R[4]); R[4]+=8
            if not rip: return
            continue
        p=pe(m[1]); r=rip-m[0]; f=None
        if p: i=bisect.bisect(p.rk,r)-1; f=p.rf[i] if i>=0 and p.rf[i][0]<=r<p.rf[i][1] else None
        if f:
            at=r-f[0]; mach=False
            while f:
                o=p.off(f[2]); v,pl,cn,fr=p.d[o:o+4]; c=struct.unpack_from('<%dH'%cn,p.d,o+4) if cn else (); i=0
                while i<cn:
                    co=c[i]&255; op=c[i]>>8&15; inf=c[i]>>12; ok=at>=co; w={0:1,1:2+inf,2:1,3:1,4:2,5:3,8:2,9:3,10:1,6:1 if v&7==1 else 2,7:3}.get(op,1)
                    if ok:
                        if op==0: R[inf]=q(R[4]); R[4]+=8
                        elif op==1: R[4]+=c[i+1]*8 if inf==0 else c[i+1]|c[i+2]<<16
                        elif op==2: R[4]+=inf*8+8
                        elif op==3: R[4]=R[fr&15]-(fr>>4)*16
                        elif op==4: R[inf]=q(R[4]+c[i+1]*8)
                        elif op==5: R[inf]=q(R[4]+(c[i+1]|c[i+2]<<16))
                        elif op==10: rip=q(R[4]+(8 if inf else 0)); R[4]=q(R[4]+(32 if inf else 24)); mach=True
                    i+=w
                f=struct.unpack_from('<III',p.d,o+4+2*((cn+1)&~1)) if v>>3&4 else None; at=1<<30
            if mach: continue
        rip=q(R[4]); R[4]+=8
        if not rip: return
if __name__=='__main__':
    r=st[6][1]; tid=U('I',r)[0]; code,fl,rec,addr,np=U('IIQQI',r+8); inf=U('15Q',r+8+32); cs,cr=U('II',r+8+152)
    print('thread',tid,'code',hex(code),'at',name(addr),'access',['read','write'][inf[0]] if inf[0]<2 else inf[0],hex(inf[1]))
    for a,R in walk(cr): print('  ',name(a))
    r=st[3][1]
    for i in range(U('I',r)[0]):
        t,_,_,_,teb,sa,ss,so,cs,c2=U('IIIIQQIIII',r+4+48*i)
        if t==tid: continue
        L=[name(a) for a,_ in walk(c2)]
        if any('AtomPlayer.exe' in x for x in L[:-3]): print('thread',t); [print('    ',x) for x in L[:14]]
