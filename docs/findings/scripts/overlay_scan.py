import os,re
R='game/extracted/fs'
res=[]
for dp,dn,fn in os.walk(R):
    for x in fn:
        p=os.path.join(dp,x)
        if x.upper().endswith(('.ADX','.GIF','.JPG','.HTML','.HTM')): continue
        d=open(p,'rb').read()
        rts=d.count(b'\x0b\x00\x09\x00'); sts=d.count(b'\x22\x4f'); lds=d.count(b'\x26\x4f')
        res.append((rts,sts,lds,len(d),os.path.relpath(p,R).replace('\\','/')))
res.sort(reverse=True)
for r in res[:14]: print(r)

