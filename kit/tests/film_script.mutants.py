[
    ('tools/film_script.py', 'for x in reversed(n.args)) + push(len(n.args))', 'for x in n.args) + push(len(n.args))'),
    ('tools/film_script.py', 'for x in reversed(n.elts)', 'for x in n.elts'),
    ('tools/film_script.py', 'd[4:] + d[:4]', 'd'),
    ('tools/film_script.py', '(LOCAL if s.inside else SET)', 'SET'),
    ('tools/film_script.py', 'jump(-whole)', 'jump(-whole + 5)'),
    ('tools/film_script.py', 'when(len(b) + 5) + b', 'when(len(b)) + b'),
    ('tools/film_script.py', "(NOT if isinstance(n.op, ast.And) else b'')", "b''"),
    ('tools/film_script.py', "ast.LtE: b + a + b'\\x48' + NOT", "ast.LtE: a + b + b'\\x48'"),
    ('tools/film_script.py', 'head = text(n.name)', "head = text(n.name + 'x')"),
    ('tools/film_script.py', 'not -32768 <= n < 32768', 'False'),
    ('tools/film_script.py', 'else s.e(n.value) + POP', 'else s.e(n.value)'),
    ('tools/film_script.py', 'code = compile_film(common + ', 'code = compile_film('),
]
