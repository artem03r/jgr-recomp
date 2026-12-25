import os,struct,collections
R='game/extracted/fs'
def afs(path):
    f=open(path,'rb'); h=f.read(8); n=struct.unpack('<I',h[4:])[0]
    t=struct.unpack('<%dI'%(2*n),f.read(8*n))
    ents=[(t[2*i],t[2*i+1]) for i in range(n)]
    # name table pointer after toc
    pos=8+8*n; f.seek(pos); np_,nl=struct.unpack('<II',f.read(8))
    names=None
    if np_>0 and nl==48*n:
        f.seek(np_); nt=f.read(nl); names=[nt[i*48:i*48+32].split(b'\0')[0].decode('latin1') for i in range(n)]
    return f,ents,names
rows=[]
mag=collections.Counter(); 
files=[]
for dp,dn,fn in os.walk(R):
    for x in fn:
        if x.upper().endswith('.AFS'): files.append(os.path.join(dp,x))
tot=collections.Counter()
for p in sorted(files):
    f,ents,names=afs(p)
    ms=collections.Counter()
    for o,s in ents:
        f.seek(o); m=f.read(4); ms[m]+=1; mag[m]+=1
    print(os.path.relpath(p,R).replace('\\','/'),os.path.getsize(p),len(ents),'names' if names else 'nonames',dict((k[:4],v) for k,v in ms.most_common(3)))
print(mag.most_common(12))

