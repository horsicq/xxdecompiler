# INCOMPLETE Python module; marked fallback bodies are not recovered source
def classify(flag, value, limit):
    if flag:
        if 0 <= value < 5:
            return 2
    elif limit:
        return 5
    return None
def bucket(flag, value, limit):
    if flag:
        if 0 <= value < 5:
            x = 2
    elif limit:
        x = 5
    return x
def check_range(flag, value, report):
    if flag:
        if not 0 <= value <= flag:
            report()
    else:
        value = 3
    return value
def last_good(items, limit):
    best = None
    for item in items:
        if not 0 <= item < limit:
            continue
        best = item
    return best
def draw(source, base):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.6, first line 41; 50 code bytes
    # 000000  SETUP_LOOP 44 (to 46) | 000002  LOAD_FAST 0 (source) | 000004  CALL_FUNCTION 0 | 000006  STORE_FAST 2 (u) | 000008  LOAD_CONST 1 (1) | 000010  LOAD_FAST 2 (u) | 000012  DUP_TOP | 000014  ROT_THREE | 000016  COMPARE_OP 0 (<) | 000018  JUMP_IF_FALSE_OR_POP 26 (to 26) | 000020  LOAD_CONST 2 (9) | 000022  COMPARE_OP 0 (<) | 000024  JUMP_FORWARD 4 (to 30) | 000026  ROT_TWO | 000028  POP_TOP | 000030  POP_JUMP_IF_TRUE 34 (to 34) | 000032  JUMP_ABSOLUTE 2 (to 2) | 000034  LOAD_CONST 3 (3) | 000036  STORE_FAST 1 (base) | 000038  LOAD_FAST 2 (u) | 000040  LOAD_FAST 1 (base) | 000042  BINARY_ADD | 000044  RETURN_VALUE | 000046  LOAD_CONST 0 (None) | 000048  RETURN_VALUE | 
def compound(f, g, h):
    if not (f.x & 3 and (g[0] is h and g[2] is None)):
        f()
    return None
def either(a, b):
    if a or 8 <= b < 10:
        a = 2
    return a
