# INCOMPLETE Python module; marked fallback bodies are not recovered source
def a(self, data):
    try:
        g(data)
    except ValueError as v:
        h(v)
    return None
def b(self, data):
    try:
        g(data)
    except ValueError as v:
        x = v
    return None
def c(self, data):
    try:
        g(data)
    except ValueError as v:
        return v
    return None
def d(self, data):
    try:
        g(data)
    except ValueError as v:
        h(v)
    print(1)
    return None
def e(data):
    try:
        g(data)
    except ValueError as v:
        h(v)
    return None
def n_f1(items, g):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # legacy handler latch may be a threaded else exit without explicit continue cleanup
    ...
    # CPython 3.9, first line 36; 94 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 84 (to 90) | 000006  STORE_FAST 2 (x) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (g) | 000012  LOAD_FAST 2 (x) | 000014  CALL_FUNCTION 1 | 000016  POP_TOP | 000018  POP_BLOCK | 000020  JUMP_FORWARD 60 (to 82) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (ValueError) | 000026  JUMP_IF_NOT_EXC_MATCH 64 (to 64) | 000028  POP_TOP | 000030  STORE_FAST 3 (e) | 000032  POP_TOP | 000034  SETUP_FINALLY 20 (to 56) | 000036  LOAD_GLOBAL 1 (h) | 000038  LOAD_FAST 3 (e) | 000040  CALL_FUNCTION 1 | 000042  POP_TOP | 000044  POP_BLOCK | 000046  POP_EXCEPT | 000048  LOAD_CONST 0 (None) | 000050  STORE_FAST 3 (e) | 000052  DELETE_FAST 3 (e) | 000054  JUMP_ABSOLUTE 4 (to 4) | 000056  LOAD_CONST 0 (None) | 000058  STORE_FAST 3 (e) | 000060  DELETE_FAST 3 (e) | 000062  RERAISE | 000064  DUP_TOP | 000066  LOAD_GLOBAL 2 (KeyError) | 000068  JUMP_IF_NOT_EXC_MATCH 80 (to 80) | 000070  POP_TOP | 000072  POP_TOP | 000074  POP_TOP | 000076  POP_EXCEPT | 000078  JUMP_ABSOLUTE 4 (to 4) | 000080  RERAISE | 000082  LOAD_GLOBAL 3 (k) | 000084  CALL_FUNCTION 0 | 000086  POP_TOP | 000088  JUMP_ABSOLUTE 4 (to 4) | 000090  LOAD_CONST 0 (None) | 000092  RETURN_VALUE | 
def n_f2(items, g):
    for x in items:
        try:
            g(x)
        except ValueError as e:
            h(e)
            continue
        k()
    return None
def n_f3(items, g):
    while items:
        try:
            g()
        except ValueError as e:
            h(e)
            break
        k()
    return None
def n_f4(g):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.9, first line 65; 86 code bytes
    # 000000  SETUP_FINALLY 74 (to 76) | 000002  SETUP_FINALLY 14 (to 18) | 000004  LOAD_FAST 0 (g) | 000006  CALL_FUNCTION 0 | 000008  POP_BLOCK | 000010  POP_BLOCK | 000012  LOAD_CONST 0 (None) | 000014  STORE_FAST 0 (g) | 000016  RETURN_VALUE | 000018  DUP_TOP | 000020  LOAD_GLOBAL 0 (ValueError) | 000022  LOAD_GLOBAL 1 (KeyError) | 000024  BUILD_TUPLE 2 | 000026  JUMP_IF_NOT_EXC_MATCH 66 (to 66) | 000028  POP_TOP | 000030  STORE_FAST 1 (exc) | 000032  POP_TOP | 000034  SETUP_FINALLY 22 (to 58) | 000036  LOAD_GLOBAL 2 (RuntimeError) | 000038  LOAD_FAST 1 (exc) | 000040  CALL_FUNCTION 1 | 000042  LOAD_FAST 1 (exc) | 000044  RAISE_VARARGS 2 | 000046  POP_BLOCK | 000048  POP_EXCEPT | 000050  LOAD_CONST 0 (None) | 000052  STORE_FAST 1 (exc) | 000054  DELETE_FAST 1 (exc) | 000056  JUMP_FORWARD 10 (to 68) | 000058  LOAD_CONST 0 (None) | 000060  STORE_FAST 1 (exc) | 000062  DELETE_FAST 1 (exc) | 000064  RERAISE | 000066  RERAISE | 000068  POP_BLOCK | 000070  LOAD_CONST 0 (None) | 000072  STORE_FAST 0 (g) | 000074  JUMP_FORWARD 6 (to 82) | 000076  LOAD_CONST 0 (None) | 000078  STORE_FAST 0 (g) | 000080  RERAISE | 000082  LOAD_CONST 0 (None) | 000084  RETURN_VALUE | 
def n_f5(g):
    try:
        g()
    except ValueError as e:
        try:
            h(e)
        except KeyError as e2:
            h(e2)
    return None
def n_f6():
    global gg
    global gg
    try:
        g()
    except ValueError as gg:
        pass
    return None
def n_f7():
    try:
        g()
    except ValueError as e:
        def inner():
            return e
        return inner
    return None
