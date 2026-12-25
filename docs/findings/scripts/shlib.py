import struct,capstone as c
FS='game/extracted/fs/'
B=0x8C010000
def load(n='1ST_READ.BIN'): return open(FS+n,'rb').read()
D=load()
def u32(a): o=(a&0x1FFFFFFF)-0x0C010000; return struct.unpack_from('<I',D,o)[0]
def u16(a): o=(a&0x1FFFFFFF)-0x0C010000; return struct.unpack_from('<H',D,o)[0]
def rb(a,n): o=(a&0x1FFFFFFF)-0x0C010000; return D[o:o+n]
md=c.Cs(c.CS_ARCH_SH,c.CS_MODE_SH4|c.CS_MODE_SHFPU|c.CS_MODE_LITTLE_ENDIAN) if hasattr(c,'CS_MODE_LITTLE_ENDIAN') else c.Cs(c.CS_ARCH_SH,c.CS_MODE_SH4|c.CS_MODE_SHFPU)
def dis(a,n=40):
    out=[]
    for i in md.disasm(rb(a,n*2),a):
        out.append('%08x  %s %s'%(i.address,i.mnemonic,i.op_str))
    return out

def dis(a,n=40):
    out=[];end=a+n*2;p=a
    while p<end:
        got=False
        for i in md.disasm(rb(p,end-p),p):
            out.append('%08x  %s %s'%(i.address,i.mnemonic,i.op_str)); p=i.address+i.size; got=True
        if p<end and (not got or True):
            if p<end:
                out.append('%08x  .word %04x'%(p,u16(p))); p+=2
    return out

import bisect
END=B+len(D)
# function starts: sts.l pr,@-r15 (0x4F22) or preceded by rts;nop, heuristic
def build_funcs():
    fs=[]
    for a in range(B+0x60,END-1,2):
        w=u16(a)
        if w==0x4F22:
            # look back a few for push of regs
            s=a
            while s-2>=B and (u16(s-2)&0xFF0F) in (0x2F06,0x2F06) or (s-2>=B and (u16(s-2)&0xF0FF)==0x4F22): s-=2
            # walk back over mov.l rN,@-r15 pushes (0x2FN6)
            while s-2>=B and (u16(s-2)&0xFF0F)==0x2F06 : s-=2
            fs.append(s)
    return sorted(set(fs))
FUNCS=None
def funcs():
    global FUNCS
    if FUNCS is None: FUNCS=build_funcs()
    return FUNCS
def func_of(a):
    f=funcs(); i=bisect.bisect_right(f,a)-1
    return f[i] if i>=0 else None
def bsr_callers(t):
    res=[]
    for a in range(B,END-1,2):
        w=u16(a)
        if (w&0xF000)==0xB000:
            d=w&0xFFF
            if d&0x800: d-=0x1000
            if a+4+d*2==t: res.append(a)
    return res
def pool_refs(v):
    res=[]
    for o in range(0,len(D)-3,4):
        if struct.unpack_from('<I',D,o)[0]==v: res.append(B+o)
    return res
def pool_users(pool):
    res=[]
    for a in range(B,END-1,2):
        w=u16(a)
        if (w&0xF000)==0xD000 and ((a+4)&~3)+(w&0xFF)*4==pool: res.append(a)
        elif (w&0xFF00)==0xC700 and ((a+4)&~3)+(w&0xFF)*4==pool: res.append(a) # mova
    return res
def callers(t):
    r=[hex(x) for x in bsr_callers(t)]
    for p in pool_refs(t):
        for u in pool_users(p): r.append('p'+hex(u))
    return r

def calllist(f,limit=0x400):
    out=[];last={}
    p=f; end=f+limit
    while p<end:
        w=u16(p)
        if (w&0xF000)==0xD000: last[(w>>8)&15]=u32(((p+4)&~3)+(w&0xFF)*4)
        elif (w&0xF000)==0xB000:
            d=w&0xFFF; d-= 0x1000 if d&0x800 else 0; out.append((p,p+4+d*2))
        elif (w&0xF0FF)==0x400B:
            r=(w>>8)&15
            out.append((p,last.get(r)))
        elif (w&0xF0FF)==0x402B or w==0x000B and u16(p+2)==0x0009 and p>f+8: 
            if w==0x000B and u16(p+2)==0x0009: break
        p+=2
    return out

