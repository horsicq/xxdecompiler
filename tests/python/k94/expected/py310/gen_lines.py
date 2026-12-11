# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K94 fixture: 3.14 generator expression and comprehension line layout (compile only).'
def present(values):
    return any(v for v in values if v is not None)
def chained(groups, out):
    out.extend(g for g in itertools.chain(*groups) if g)
def one_line(values):
    return list(v for v in values if v > 1)
def two_filters(values):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.10, first line 21; 18 code bytes
    # 000000  LOAD_GLOBAL 0 (list)
    # 000002  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000004  LOAD_CONST 2 (two_filters.<locals>.<genexpr>)
    # 000006  MAKE_FUNCTION 0
    # 000008  LOAD_FAST 0 (values)
    # 000010  GET_ITER
    # 000012  CALL_FUNCTION 1
    # 000014  CALL_FUNCTION 1
    # 000016  RETURN_VALUE
    # child definition: creation site unknown inside fallback
    # <genexpr>
    # CPython 3.10, first line 22; 36 code bytes
    # 000000  GEN_START 0
    # 000002  LOAD_FAST 0 (.0)
    # 000004  FOR_ITER 13 (to 32)
    # 000006  STORE_FAST 1 (v)
    # 000008  LOAD_FAST 1 (v)
    # 000010  LOAD_CONST 0 (1)
    # 000012  COMPARE_OP 4 (>)
    # 000014  POP_JUMP_IF_FALSE 15 (to 30)
    # 000016  LOAD_FAST 1 (v)
    # 000018  LOAD_CONST 1 (9)
    # 000020  COMPARE_OP 0 (<)
    # 000022  POP_JUMP_IF_FALSE 2 (to 4)
    # 000024  LOAD_FAST 1 (v)
    # 000026  YIELD_VALUE
    # 000028  POP_TOP
    # 000030  JUMP_ABSOLUTE 2 (to 4)
    # 000032  LOAD_CONST 2 (None)
    # 000034  RETURN_VALUE
def restore(rows, key):
    total = [r for r in rows]
    count = len(total)
    return count, key
def record(code, text, name):
    entry = len(text), None, [line + '\x0a' for line in text.splitlines()], name
    pending = [code]
    return entry, pending
