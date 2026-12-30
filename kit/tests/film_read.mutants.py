[
    ('tools/film_read.py', "if fl&bit: R[r]=w; r+=1", "if fl&bit: R[r]=w"),
    ('tools/film_read.py', "if op==0x8E and rr: R[rr]=t", "if op==0x8E and rr: R[rr+1]=t"),
    ('tools/film_read.py', "x=d[q+4:q+8]+d[q:q+4]", "x=d[q:q+8]"),
    ('tools/film_read.py', "t=a+struct.unpack_from('<h',d,b)[0]", "t=at+struct.unpack_from('<h',d,b)[0]"),
    ('tools/film_read.py', "y=pop(); x=pop(); st.append(f'({x} {N[op]} {y})')", "x=pop(); y=pop(); st.append(f'({x} {N[op]} {y})')"),
    ('tools/film_read.py', "struct.unpack_from('<h',d,b)", "struct.unpack_from('<H',d,b)"),
    ('tools/film_read.py', "if not (x[:1]=='r' and x[1:].isdigit()): emit(x,at)", "emit(x,at)"),
    ('tools/film_read.py', "if n == 63: n = struct.unpack_from('<I', d, at + 2)[0]; k = 6", "if n == 63: n = struct.unpack_from('<I', d, at + 2)[0]"),
    ('tools/film_read.py', "if at + k + n > len(d): raise", "if False: raise"),
    ('tools/film_read.py', "return d[:struct.unpack_from('<I', d, 4)[0]]", "return d"),
    ('tools/film_read.py', "N.get(op,hex(op))", "'?'"),
    ('tools/film_read.py', "names[i]=x", "names[i+1]=x"),
]
