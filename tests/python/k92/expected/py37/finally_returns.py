# INCOMPLETE Python module; marked fallback bodies are not recovered source
def a(f):
    try:
        return f()
    finally:
        g()
def b(f):
    try:
        x = f()
        return x
    finally:
        g()
def c(f):
    try:
        if f:
            return 1
        h()
    finally:
        g()
    return 2
def d(f):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.7, first line 27; 24 code bytes
    # 000000  SETUP_FINALLY 6 (to 8) | 000002  LOAD_FAST 0 (f) | 000004  CALL_FUNCTION 0 | 000006  RETURN_VALUE | 000008  LOAD_FAST 0 (f) | 000010  POP_JUMP_IF_FALSE 18 (to 18) | 000012  LOAD_GLOBAL 0 (g) | 000014  CALL_FUNCTION 0 | 000016  POP_TOP | 000018  END_FINALLY | 000020  LOAD_CONST 0 (None) | 000022  RETURN_VALUE | 
def handled(f):
    try:
        return f()
    except KeyError:
        return None
    finally:
        g()
def nested(f):
    try:
        try:
            return f()
        finally:
            g()
    finally:
        h()
def in_loop(items):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.7, first line 51; 34 code bytes
    # 000000  SETUP_LOOP 28 (to 30) | 000002  LOAD_FAST 0 (items) | 000004  GET_ITER | 000006  FOR_ITER 20 (to 28) | 000008  STORE_FAST 1 (f) | 000010  SETUP_FINALLY 6 (to 18) | 000012  LOAD_FAST 1 (f) | 000014  CALL_FUNCTION 0 | 000016  RETURN_VALUE | 000018  LOAD_GLOBAL 0 (g) | 000020  CALL_FUNCTION 0 | 000022  POP_TOP | 000024  END_FINALLY | 000026  JUMP_ABSOLUTE 6 (to 6) | 000028  POP_BLOCK | 000030  LOAD_CONST 0 (None) | 000032  RETURN_VALUE | 
def returns_in_final(f):
    try:
        f()
    finally:
        return g()
def in_with(cm, f):
    with cm:
        try:
            return f()
        finally:
            g()
def two(f, flag):
    try:
        if flag:
            return f()
        return None
    finally:
        g()
def gen(f):
    try:
        (yield f())
        return None
    finally:
        g()
def mid_return(loop):
    try:
        x = f()
        if not x:
            return None
        g(x)
    finally:
        h()
