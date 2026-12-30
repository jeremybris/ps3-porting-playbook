"""Reads the scripts of a game's Flash menus (Scaleform GFx, ActionScript 1 and 2) back into lines that a person can follow:
    python tools/film_read.py FILM                 its tags, and the scripts in it by name (classes are __Packages.a.b)
    python tools/film_read.py FILM PART [PART ..]  the scripts whose name has PART in it
FILM: a file that begins with GFX, FWS, CFX or CWS. Each line starts with its place in the unpacked film. Jumps stay jumps ("if (..) goto 25E8"): this is for reading, not for compiling again. rN is a register.
What it does not know stands in <..>. The way back, from a script to bytecode: film_script.py. How a page of settings gets into such a film: features/page-in-a-flash-menu. Test: tests/film_read_test.py. Written by an AI (Claude)."""
import struct, sys, zlib
def unpack(d):
    if d[:3] not in (b'GFX', b'FWS', b'CFX', b'CWS'): raise ValueError('not a Flash film')
    if d[:1] == b'C': d = (b'GFX' if d[1:3] == b'FX' else b'FWS') + d[3:8] + zlib.decompressobj().decompress(d[8:])
    return d[:struct.unpack_from('<I', d, 4)[0]]
def body(d): return 8 + (5 + (d[8] >> 3) * 4 + 7) // 8 + 4      # behind the head: the first tag
def tags(d, at):                                                 # kind, where it starts, where its content starts, how long that is
    while at + 2 <= len(d):
        h = struct.unpack_from('<H', d, at)[0]; n = h & 63; k = 2
        if n == 63: n = struct.unpack_from('<I', d, at + 2)[0]; k = 6
        if at + k + n > len(d): raise ValueError(f'the tag at {at:X} is longer than the film')
        yield h >> 6, at, at + k, n; at += k + n
        if h >> 6 == 0: return
N={4:'next',5:'prev',6:'play',7:'stop',0x0A:'+',0x0B:'-',0x0C:'*',0x0D:'/',0x0E:'==n',0x0F:'<n',0x10:'&&',0x11:'||',0x12:'!',0x13:'eq',0x17:'pop',0x18:'int',0x1C:'getvar',0x1D:'setvar',0x21:'cat',0x26:'trace',0x34:'time',0x3A:'delete',0x3C:'deflocal',0x3D:'call',0x3E:'return',0x3F:'%',0x40:'new',0x41:'local',0x42:'array',0x43:'object',0x44:'typeof',0x46:'enum',0x47:'+',0x48:'<',0x49:'==',0x4A:'num',0x4B:'str',0x4C:'dup',0x4D:'swap',0x4E:'getm',0x4F:'setm',0x50:'inc',0x51:'dec',0x52:'callm',0x53:'newm',0x54:'instanceof',0x55:'enum2',0x60:'&',0x61:'|',0x62:'^',0x63:'<<',0x64:'>>',0x65:'>>>',0x66:'===',0x67:'>',0x69:'extends',0x87:'store',0x88:'pool',0x8E:'func2',0x96:'push',0x99:'jump',0x9B:'func',0x9D:'if',0x9A:'geturl2'}
BIN={0x0A,0x0B,0x0C,0x0D,0x3F,0x47,0x48,0x49,0x66,0x67,0x60,0x61,0x62,0x63,0x64,0x21,0x10,0x11,0x13,0x0E,0x0F,0x54}
def cs(d,a):
    e=d.index(0,a); return d[a:e].decode('latin1'),e+1
class A:
    def __init__(s,d): s.d=d; s.pool=[]
    def run(s,a,end,ind,regs):
        d=s.d; st=[]; out=[]; pad='  '*ind
        pop=lambda: st.pop() if st else '<?>'
        def emit(x,at): out.append(f'{at:06X} {pad}{x}')
        while a<end:
            at=a; op=d[a]; n=0; a+=1
            if op>=0x80: n=struct.unpack_from('<H',d,a)[0]; a+=2
            b=a; a+=n
            if op==0: 
                if at+1<end: continue
                break
            if op==0x88:
                k=struct.unpack_from('<H',d,b)[0]; q=b+2; s.pool=[]
                for _ in range(k): t,q=cs(d,q); s.pool.append(t)
            elif op==0x96:
                q=b
                while q<a:
                    t=d[q]; q+=1
                    if t==0: v,q=cs(d,q); st.append(repr(v))
                    elif t==1: st.append('%g'%struct.unpack_from('<f',d,q)[0]); q+=4
                    elif t==2: st.append('null')
                    elif t==3: st.append('undefined')
                    elif t==4: st.append(regs.get(d[q],f'r{d[q]}')); q+=1
                    elif t==5: st.append('true' if d[q] else 'false'); q+=1
                    elif t==6: x=d[q+4:q+8]+d[q:q+4]; st.append('%g'%struct.unpack('<d',x)[0]); q+=8
                    elif t==7: st.append(str(struct.unpack_from('<i',d,q)[0])); q+=4
                    elif t in(8,9):
                        i=d[q] if t==8 else struct.unpack_from('<H',d,q)[0]; q+=1 if t==8 else 2; st.append(repr(s.pool[i]) if i<len(s.pool) else f'pool{i}')
            elif op in(0x8E,0x9B):
                name,q=cs(d,b); np=struct.unpack_from('<H',d,q)[0]; q+=2; R={}; ps=[]; 
                if op==0x8E:
                    nr=d[q]; fl=struct.unpack_from('<H',d,q+1)[0]; q+=3; r=1
                    for bit,w in((1,'this'),(4,'arguments'),(16,'super'),(64,'_root'),(128,'_parent'),(256,'_global')):
                        if fl&bit: R[r]=w; r+=1
                for _ in range(np):
                    if op==0x8E: rr=d[q]; q+=1
                    t,q=cs(d,q); ps.append(t)
                    if op==0x8E and rr: R[rr]=t
                size=struct.unpack_from('<H',d,q)[0]; o=s.run(a,a+size,ind+1,R); fn=f'function {name}({", ".join(ps)}) [{at:X}, {size}] {{\n'+'\n'.join(o)+f'\n{pad}       }}'; a+=size
                if name: emit(fn,at)
                else: st.append(fn)
            elif op in(0x99,0x9D):
                t=a+struct.unpack_from('<h',d,b)[0]
                emit(f'goto {t:X}' if op==0x99 else f'if ({pop()}) goto {t:X}',at)
            elif op in BIN: y=pop(); x=pop(); st.append(f'({x} {N[op]} {y})')
            elif op==0x12: st.append('!'+pop())
            elif op==0x1C: x=pop(); st.append(x[1:-1] if x[:1]=="'" else f'eval({x})')
            elif op==0x1D: v=pop(); k=pop(); emit(f'{k.strip(chr(39))} = {v}',at)
            elif op==0x3C: v=pop(); k=pop(); emit(f'var {k.strip(chr(39))} = {v}',at)
            elif op==0x41: emit(f'var {pop()}',at)
            elif op==0x4E: k=pop(); o=pop(); st.append(f'{o}.{k[1:-1]}' if k[:1]=="'" else f'{o}[{k}]')
            elif op==0x4F: v=pop(); k=pop(); o=pop(); emit((f'{o}.{k[1:-1]}' if k[:1]=="'" else f'{o}[{k}]')+f' = {v}',at)
            elif op in(0x3D,0x40): f=pop(); k=pop(); g=[pop() for _ in range(int(k) if k.isdigit() else 0)]; st.append(('new ' if op==0x40 else '')+f.strip("'")+'('+', '.join(g)+')')
            elif op in(0x52,0x53): f=pop(); o=pop(); k=pop(); g=[pop() for _ in range(int(k) if k.isdigit() else 0)]; st.append(('new ' if op==0x53 else '')+o+('' if f in("''",'undefined') else '.'+f.strip("'"))+'('+', '.join(g)+')')
            elif op==0x42: k=pop(); st.append('['+', '.join(pop() for _ in range(int(k) if k.isdigit() else 0))+']')
            elif op==0x43:
                k=pop(); g=[]
                for _ in range(int(k) if k.isdigit() else 0): v=pop(); g.append(pop().strip("'")+': '+v)
                st.append('{'+', '.join(g[::-1])+'}')
            elif op==0x17:
                x=pop()
                if not (x[:1]=='r' and x[1:].isdigit()): emit(x,at)      # a register that was only given a value
            elif op==0x3E: emit('return '+pop(),at)
            elif op==0x4C: x=pop(); st+= [x,x]
            elif op==0x4D: x=pop(); y=pop(); st+=[x,y]
            elif op==0x50: st.append(f'({pop()} + 1)')
            elif op==0x51: st.append(f'({pop()} - 1)')
            elif op==0x87: regs=dict(regs); r=d[b]; emit(f'r{r} := {st[-1] if st else "?"}',at); (st and st.__setitem__(-1,f'r{r}')); regs.pop(r,None)
            elif op in(0x18,0x4A,0x4B,0x44,0x55,0x46): st.append(f'{N[op]}({pop()})')
            elif op==0x26: emit(f'trace({pop()})',at)
            else: emit(f'<{N.get(op,hex(op))}> {d[b:a].hex()[:40]}',at)
        if st: out.append(f'       {pad}left: {st}')
        return out
def parts(d):
    names={}
    for t,s,b,n in tags(d,body(d)):
        if t==56:
            q=b+2
            for _ in range(struct.unpack_from('<H',d,b)[0]): i=struct.unpack_from('<H',d,q)[0]; x,q=cs(d,q+2); names[i]=x
        if t==59: yield names.get(struct.unpack_from('<H',d,b)[0],'?'),b+2,b+n
        if t==12: yield f'DoAction@{s:X}',b,b+n
def read(d, code): return A(d).run(code[0], code[1], 0, {})
def main():
    if len(sys.argv) < 2: sys.exit(__doc__)
    d = unpack(open(sys.argv[1], 'rb').read())
    if len(sys.argv) == 2:
        kinds = {}
        for t, *_ in tags(d, body(d)): kinds[t] = kinds.get(t, 0) + 1
        print(f'version {d[3]}, {len(d)} bytes, tags (kind: how many)', kinds)
    for name, a, e in parts(d):
        if len(sys.argv) == 2: print(f'{a:06X} {e - a:6} {name}')
        elif any(x in name for x in sys.argv[2:]): print('=====', name); print('\n'.join(read(d, (a, e))))
if __name__ == '__main__': main()
