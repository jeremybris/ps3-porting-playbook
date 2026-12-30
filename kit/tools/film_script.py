"""Scripts of a port's own for a game's Flash menus (Scaleform GFx and the like): python tools/film_script.py OUT.h IN.py [IN.py ...] [--before COMMON.py]
The IN files are written in the grammar of Python and mean ActionScript 1 and 2 (AVM1, Flash 6 to 8). This turns each into the films' bytecode, the content of one DoAction tag, as an array film_NAME in the header OUT.h.
Known: names, numbers, texts, lists, a.b, a[b], calls, + - * / %, comparisons, and/or/not, x if c else y, if, while, return, functions, None (undefined), geturl(address, text). Anything else is refused with its line.
A name that is given a value inside a function is the function's own; go by _root for everything of the film. COMMON.py stands before each of the others. How such a script gets into the game's film:
features/page-in-a-flash-menu. Test: tests/film_script_test.py. Written by an AI (Claude)."""
import ast, struct, sys
from pathlib import Path
def text(s): return s.encode('utf8') + b'\0'
def tag(code, body): return bytes([code]) + struct.pack('<H', len(body)) + body
def push(v):
    if v is None: p = b'\3'
    elif v is True or v is False: p = bytes([5, v])
    elif isinstance(v, int) and abs(v) < 1 << 31: p = b'\7' + struct.pack('<i', v)
    elif isinstance(v, (int, float)): d = struct.pack('<d', v); p = b'\6' + d[4:] + d[:4]
    else: p = b'\0' + text(v)
    return tag(0x96, p)
GET, SET, MEMBER, PUT, CALL, METHOD, NOT, DUP, POP, LOCAL = (bytes([x]) for x in (0x1C, 0x1D, 0x4E, 0x4F, 0x3D, 0x52, 0x12, 0x4C, 0x17, 0x3C))
OPS = {ast.Add: 0x47, ast.Sub: 0x0B, ast.Mult: 0x0C, ast.Div: 0x0D, ast.Mod: 0x3F}
def far(n):
    if not -32768 <= n < 32768: sys.exit('a jump of more than 32767 bytes: split the function')
    return struct.pack('<h', n)
def when(n): return tag(0x9D, far(n))                                  # goes on n bytes further if the top is true
def jump(n): return tag(0x99, far(n))
class Film:
    def __init__(s): s.inside = False
    def wrong(s, n, why): sys.exit(f'line {n.lineno}: {why}: {ast.unparse(n)}')
    def e(s, n):
        if isinstance(n, ast.Constant): return push(n.value)
        if isinstance(n, ast.Name): return push(n.id) + GET
        if isinstance(n, ast.Attribute): return s.e(n.value) + push(n.attr) + MEMBER
        if isinstance(n, ast.Subscript): return s.e(n.value) + s.e(n.slice) + MEMBER
        if isinstance(n, ast.List): return b''.join(s.e(x) for x in reversed(n.elts)) + push(len(n.elts)) + b'\x42'
        if isinstance(n, ast.BinOp) and type(n.op) in OPS: return s.e(n.left) + s.e(n.right) + bytes([OPS[type(n.op)]])
        if isinstance(n, ast.UnaryOp):
            if isinstance(n.op, ast.Not): return s.e(n.operand) + NOT
            if isinstance(n.op, ast.USub): return push(-n.operand.value) if isinstance(n.operand, ast.Constant) else push(0) + s.e(n.operand) + b'\x0B'
        if isinstance(n, ast.Compare) and len(n.ops) == 1:
            a, b = s.e(n.left), s.e(n.comparators[0]); o = type(n.ops[0])
            r = {ast.Eq: a + b + b'\x49', ast.NotEq: a + b + b'\x49' + NOT, ast.Lt: a + b + b'\x48', ast.Gt: b + a + b'\x48', ast.LtE: b + a + b'\x48' + NOT, ast.GtE: a + b + b'\x48' + NOT}.get(o)
            if r: return r
        if isinstance(n, ast.BoolOp):
            r = s.e(n.values[-1])
            for x in reversed(n.values[:-1]): r = s.e(x) + DUP + (NOT if isinstance(n.op, ast.And) else b'') + when(1 + len(r)) + POP + r
            return r
        if isinstance(n, ast.IfExp): a, b = s.e(n.body), s.e(n.orelse); b += jump(len(a)); return s.e(n.test) + when(len(b)) + b + a
        if isinstance(n, ast.Call) and not n.keywords:
            if isinstance(n.func, ast.Name) and n.func.id == 'geturl': return s.e(n.args[0]) + s.e(n.args[1]) + b'\x9A\1\0\0' + push(None)
            a = b''.join(s.e(x) for x in reversed(n.args)) + push(len(n.args))
            if isinstance(n.func, ast.Name): return a + push(n.func.id) + CALL
            if isinstance(n.func, ast.Attribute): return a + s.e(n.func.value) + push(n.func.attr) + METHOD
        s.wrong(n, 'not known')
    def give(s, t, value):
        if isinstance(t, ast.Name): return push(t.id) + value + (LOCAL if s.inside else SET)
        if isinstance(t, ast.Attribute): return s.e(t.value) + push(t.attr) + value + PUT
        if isinstance(t, ast.Subscript): return s.e(t.value) + s.e(t.slice) + value + PUT
        s.wrong(t, 'cannot be given a value')
    def body(s, l): return b''.join(s.s(x) for x in l)
    def s(s, n):
        if isinstance(n, ast.Expr): return b'' if isinstance(n.value, ast.Constant) else s.e(n.value) + POP
        if isinstance(n, ast.Assign) and len(n.targets) == 1: return s.give(n.targets[0], s.e(n.value))
        if isinstance(n, ast.AugAssign) and type(n.op) in OPS: return s.give(n.target, s.e(n.target) + s.e(n.value) + bytes([OPS[type(n.op)]]))
        if isinstance(n, ast.If): a, b = s.body(n.body), s.body(n.orelse); b += jump(len(a)); return s.e(n.test) + when(len(b)) + b + a
        if isinstance(n, ast.While) and not n.orelse:
            t, b = s.e(n.test) + NOT, s.body(n.body); whole = len(t) + 5 + len(b) + 5; return t + when(len(b) + 5) + b + jump(-whole)
        if isinstance(n, ast.Return): return (s.e(n.value) if n.value else push(None)) + b'\x3E'
        if isinstance(n, ast.Pass): return b''
        if isinstance(n, ast.FunctionDef):
            s.inside = True; code = s.body(n.body); s.inside = False; names = [a.arg for a in n.args.args]
            if len(code) > 65535: s.wrong(n, 'longer than 65535 bytes')
            head = text(n.name) + struct.pack('<H', len(names)) + b''.join(map(text, names)) + struct.pack('<H', len(code)); return b'\x9B' + struct.pack('<H', len(head)) + head + code
        s.wrong(n, 'not known')
def compile_film(source): return Film().body(ast.parse(source).body) + b'\0'
def main():
    a = sys.argv[1:]; common = ''
    if '--before' in a: i = a.index('--before'); common = Path(a[i + 1]).read_text('utf8') + '\n'; del a[i:i + 2]
    if len(a) < 2: sys.exit(__doc__)
    out = ['// Made by tools/film_script.py: our own scripts for the menu films. Do not edit', '#pragma once', 'namespace tmx::rt {']
    for f in map(Path, a[1:]):
        code = compile_film(common + f.read_text('utf8')); print(f'{f.name}: {len(code)} bytes'); out.append(f'inline constexpr unsigned char film_{f.stem}[] = {{')
        out += ['    ' + ' '.join(f'{x},' for x in code[i:i + 48]) for i in range(0, len(code), 48)] + ['};']
    Path(a[0]).write_text('\n'.join(out + ['}', '']), 'utf8', newline='\n')
if __name__ == '__main__': main()
