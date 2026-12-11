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
    # CPython 3.11, first line 21; 52 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (NULL + list)
    # 000014  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000016  MAKE_FUNCTION 0
    # 000018  LOAD_FAST 0 (values)
    # 000020  GET_ITER
    # 000022  PRECALL 0
    # 000026  CALL 0
    # 000036  PRECALL 1
    # 000040  CALL 1
    # 000050  RETURN_VALUE
    # child definition: creation site unknown inside fallback
    # two_filters.<locals>.<genexpr>
    # CPython 3.11, first line 22; 50 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  LOAD_FAST 0 (.0)
    # 000008  FOR_ITER 18 (to 46)
    # 000010  STORE_FAST 1 (v)
    # 000012  LOAD_FAST 1 (v)
    # 000014  LOAD_CONST 0 (1)
    # 000016  COMPARE_OP 4 (>)
    # 000022  POP_JUMP_FORWARD_IF_FALSE 10 (to 44)
    # 000024  LOAD_FAST 1 (v)
    # 000026  LOAD_CONST 1 (9)
    # 000028  COMPARE_OP 0 (<)
    # 000034  POP_JUMP_BACKWARD_IF_FALSE 14 (to 8)
    # 000036  LOAD_FAST 1 (v)
    # 000038  YIELD_VALUE
    # 000040  RESUME 1
    # 000042  POP_TOP
    # 000044  JUMP_BACKWARD 19 (to 8)
    # 000046  LOAD_CONST 2 (None)
    # 000048  RETURN_VALUE
def restore(rows, key):
    total = [r for r in rows]
    count = len(total)
    return count, key
def record(code, text, name):
    entry = len(text), None, [line + '\x0a' for line in text.splitlines()], name
    pending = [code]
    return entry, pending
