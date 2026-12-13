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
    # CPython 3.8, first line 41; 42 code bytes
    # 000000  LOAD_FAST 0 (source) | 000002  CALL_FUNCTION 0 | 000004  STORE_FAST 2 (u) | 000006  LOAD_CONST 1 (1) | 000008  LOAD_FAST 2 (u) | 000010  DUP_TOP | 000012  ROT_THREE | 000014  COMPARE_OP 0 (<) | 000016  POP_JUMP_IF_FALSE 26 (to 26) | 000018  LOAD_CONST 2 (9) | 000020  COMPARE_OP 0 (<) | 000022  POP_JUMP_IF_TRUE 30 (to 30) | 000024  JUMP_ABSOLUTE 0 (to 0) | 000026  POP_TOP | 000028  JUMP_ABSOLUTE 0 (to 0) | 000030  LOAD_CONST 3 (3) | 000032  STORE_FAST 1 (base) | 000034  LOAD_FAST 2 (u) | 000036  LOAD_FAST 1 (base) | 000038  BINARY_ADD | 000040  RETURN_VALUE | 
def compound(f, g, h):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.8, first line 50; 44 code bytes
    # 000000  LOAD_FAST 0 (f) | 000002  LOAD_ATTR 0 (x) | 000004  LOAD_CONST 1 (3) | 000006  BINARY_AND | 000008  POP_JUMP_IF_FALSE 34 (to 34) | 000010  LOAD_FAST 1 (g) | 000012  LOAD_CONST 2 (0) | 000014  BINARY_SUBSCR | 000016  LOAD_FAST 2 (h) | 000018  COMPARE_OP 8 (is) | 000020  POP_JUMP_IF_FALSE 34 (to 34) | 000022  LOAD_FAST 1 (g) | 000024  LOAD_CONST 3 (2) | 000026  BINARY_SUBSCR | 000028  LOAD_CONST 0 (None) | 000030  COMPARE_OP 8 (is) | 000032  POP_JUMP_IF_TRUE 40 (to 40) | 000034  LOAD_FAST 0 (f) | 000036  CALL_FUNCTION 0 | 000038  POP_TOP | 000040  LOAD_CONST 0 (None) | 000042  RETURN_VALUE | 
def either(a, b):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.8, first line 55; 36 code bytes
    # 000000  LOAD_FAST 0 (a) | 000002  POP_JUMP_IF_TRUE 28 (to 28) | 000004  LOAD_CONST 1 (8) | 000006  LOAD_FAST 1 (b) | 000008  DUP_TOP | 000010  ROT_THREE | 000012  COMPARE_OP 1 (<=) | 000014  POP_JUMP_IF_FALSE 24 (to 24) | 000016  LOAD_CONST 2 (10) | 000018  COMPARE_OP 0 (<) | 000020  POP_JUMP_IF_FALSE 32 (to 32) | 000022  JUMP_FORWARD 4 (to 28) | 000024  POP_TOP | 000026  JUMP_FORWARD 4 (to 32) | 000028  LOAD_CONST 3 (2) | 000030  STORE_FAST 0 (a) | 000032  LOAD_FAST 0 (a) | 000034  RETURN_VALUE | 
