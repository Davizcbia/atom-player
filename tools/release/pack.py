# Makes what the updater (src/Update.cpp) looks for at the newest release. Nothing here goes to the net.
#   pack.py mark <release folder> <version>            writes release.txt: this copy is a release and may be changed by updates
#   pack.py make <release folder> <old release folder> <version> <old version> <into> <notes.txt> [date]
#        -> AtomPlayer-<version>-update.bin (only the files that are others than in the old one), update.json
#        notes.txt: one line for each thing that is new, short: Chinese || English
# Both files go to the GitHub release beside the zip.
import sys,os,json,hashlib,zlib,struct,datetime
def sha(b): return hashlib.sha256(b).hexdigest()
def files(d):
    for r,_,n in os.walk(d):
        for f in n: yield os.path.relpath(os.path.join(r,f),d).replace('\\','/')
def mine(p): return p.lower()=='settings.ini' or p.lower().endswith('.log') or p.lower().split('/')[0] in ('logos','update','songs') # the person's own: never in a package
def read(p): return open(p,'rb').read()
def mark(d,v): open(d+'/release.txt','w',newline='\n').write(v+' '+sha(read(d+'/AtomPlayer.exe'))+'\n')
if __name__=='__main__':
    a=sys.argv[1:]
    if a[0]=='mark': mark(a[1],a[2])
    elif a[0]=='make':
        new,old,v,ov,to,notes=a[1:7]; os.makedirs(to,exist_ok=True)
        w=open(new+'/release.txt').read().split() if os.path.exists(new+'/release.txt') else []
        if w!=[v,sha(read(new+'/AtomPlayer.exe'))]: sys.exit('release.txt does not fit: run "pack.py mark" on the new folder after its last change')
        L=[];B=[]
        for p in sorted(files(new)):
            if mine(p): continue
            b=read(new+'/'+p)
            if os.path.exists(old+'/'+p) and read(old+'/'+p)==b: continue
            z=struct.pack('>I',len(b))+zlib.compress(b,9); L.append(dict(path=p,size=len(b),sha256=sha(b),packed=len(z))); B.append(z)
        head=json.dumps(L).encode(); name='AtomPlayer-%s-update.bin'%v
        with open(to+'/'+name,'wb') as f: f.write(b'ATOMUPD1'+struct.pack('<I',len(head))+head+b''.join(B))
        z=read(to+'/'+name); lines=[l.split('||') for l in open(notes,encoding='utf-8') if l.strip()]; text=[l[0].strip() for l in lines]; english=[l[1].strip() for l in lines if len(l)>1]
        m=json.dumps(dict(version=v,date=a[7] if len(a)>7 else datetime.date.today().isoformat(),least=ov,package=name,size=len(z),sha256=sha(z),zh=text,en=english),ensure_ascii=False,indent=1).encode()
        open(to+'/update.json','wb').write(m)
        print('%d files, %.1f MB'%(len(L),len(z)/1048576)); print('\n'.join('  %s %d'%(l['path'],l['size']) for l in L))
    else: sys.exit(__doc__)
