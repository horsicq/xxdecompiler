# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K94 fixture: 3.14 generator expression and comprehension line layout (compile only).'
def present(values):
    return any(v
     for v in values
     if v is not None)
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
    # CPython 3.12, first line 21; 38 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (NULL + list)
    # 000012  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000014  MAKE_FUNCTION 0
    # 000016  LOAD_FAST 0 (values)
    # 000018  GET_ITER
    # 000020  CALL 0
    # 000028  CALL 1
    # 000036  RETURN_VALUE
    # child definition: creation site unknown inside fallback
    # two_filters.<locals>.<genexpr>
    # CPython 3.12, first line 22; 52 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  LOAD_FAST 0 (.0)
    # 000008  FOR_ITER 16 (to 44)
    # 000012  STORE_FAST 1 (v)
    # 000014  LOAD_FAST 1 (v)
    # 000016  LOAD_CONST 0 (1)
    # 000018  COMPARE_OP 68 (>)
    # 000022  POP_JUMP_IF_FALSE 9 (to 42)
    # 000024  LOAD_FAST 1 (v)
    # 000026  LOAD_CONST 1 (9)
    # 000028  COMPARE_OP 2 (<)
    # 000032  POP_JUMP_IF_FALSE 4 (to 42)
    # 000034  LOAD_FAST 1 (v)
    # 000036  YIELD_VALUE 1
    # 000038  RESUME 1
    # 000040  POP_TOP
    # 000042  JUMP_BACKWARD 18 (to 8)
    # 000044  END_FOR
    # 000046  RETURN_CONST 2 (None)
    # 000048  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000050  RERAISE 1
    # exception table: 4 encoded bytes (validated)
    # exception bytes +0: 82 16 18 01
def restore(rows, key):
    total = [r for r in rows]
    count = len(total)
    return count, key
def record(code, text, name):
    entry = len(text), None, [line + '\x0a' for line in text.splitlines()], name
    pending = [code]
    return entry, pending
