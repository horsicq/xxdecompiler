# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K94 fixture: 3.14 generator expression and comprehension line layout (compile only).'
def present(values):
    return any(v
     for v in values
     if not v is None)
def chained(groups, out):
    out.extend(g
     for g in itertools.chain(*groups)
     if g)
def one_line(values):
    return list(v for v in values if v > 1)
def two_filters(values):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.14, first line 21; 38 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (list + NULL)
    # 000012  LOAD_CONST 0 (<marshal kind 19, count 0>)
    # 000014  MAKE_FUNCTION
    # 000016  LOAD_FAST_BORROW 0 (values)
    # 000018  GET_ITER
    # 000020  CALL 0
    # 000028  CALL 1
    # 000036  RETURN_VALUE
    # FALLBACK code-child placeholder; body and creation site unknown
    # <genexpr>
    (None for _opaque_item in ())
def restore(rows, key):
    total = [r for r in rows]
    count = len(total)
    return count, key
def record(code, text, name):
    entry = len(text), None, [line + '\x0a' for line in text.splitlines()], (
    name)
    pending = [code]
    return entry, pending
