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
    # CPython 3.8, first line 36; 94 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 84 (to 90) | 000006  STORE_FAST 2 (x) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (g) | 000012  LOAD_FAST 2 (x) | 000014  CALL_FUNCTION 1 | 000016  POP_TOP | 000018  POP_BLOCK | 000020  JUMP_FORWARD 60 (to 82) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (ValueError) | 000026  COMPARE_OP 10 (exception match) | 000028  POP_JUMP_IF_FALSE 62 (to 62) | 000030  POP_TOP | 000032  STORE_FAST 3 (e) | 000034  POP_TOP | 000036  SETUP_FINALLY 12 (to 50) | 000038  LOAD_GLOBAL 1 (h) | 000040  LOAD_FAST 3 (e) | 000042  CALL_FUNCTION 1 | 000044  POP_TOP | 000046  POP_BLOCK | 000048  BEGIN_FINALLY | 000050  LOAD_CONST 0 (None) | 000052  STORE_FAST 3 (e) | 000054  DELETE_FAST 3 (e) | 000056  END_FINALLY | 000058  POP_EXCEPT | 000060  JUMP_ABSOLUTE 4 (to 4) | 000062  DUP_TOP | 000064  LOAD_GLOBAL 2 (KeyError) | 000066  COMPARE_OP 10 (exception match) | 000068  POP_JUMP_IF_FALSE 80 (to 80) | 000070  POP_TOP | 000072  POP_TOP | 000074  POP_TOP | 000076  POP_EXCEPT | 000078  JUMP_ABSOLUTE 4 (to 4) | 000080  END_FINALLY | 000082  LOAD_GLOBAL 3 (k) | 000084  CALL_FUNCTION 0 | 000086  POP_TOP | 000088  JUMP_ABSOLUTE 4 (to 4) | 000090  LOAD_CONST 0 (None) | 000092  RETURN_VALUE | 
def n_f2(items, g):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 47; 84 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 74 (to 80) | 000006  STORE_FAST 2 (x) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (g) | 000012  LOAD_FAST 2 (x) | 000014  CALL_FUNCTION 1 | 000016  POP_TOP | 000018  POP_BLOCK | 000020  JUMP_FORWARD 50 (to 72) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (ValueError) | 000026  COMPARE_OP 10 (exception match) | 000028  POP_JUMP_IF_FALSE 70 (to 70) | 000030  POP_TOP | 000032  STORE_FAST 3 (e) | 000034  POP_TOP | 000036  SETUP_FINALLY 20 (to 58) | 000038  LOAD_GLOBAL 1 (h) | 000040  LOAD_FAST 3 (e) | 000042  CALL_FUNCTION 1 | 000044  POP_TOP | 000046  POP_BLOCK | 000048  POP_EXCEPT | 000050  CALL_FINALLY 6 (to 58) | 000052  JUMP_ABSOLUTE 4 (to 4) | 000054  POP_BLOCK | 000056  BEGIN_FINALLY | 000058  LOAD_CONST 0 (None) | 000060  STORE_FAST 3 (e) | 000062  DELETE_FAST 3 (e) | 000064  END_FINALLY | 000066  POP_EXCEPT | 000068  JUMP_FORWARD 2 (to 72) | 000070  END_FINALLY | 000072  LOAD_GLOBAL 2 (k) | 000074  CALL_FUNCTION 0 | 000076  POP_TOP | 000078  JUMP_ABSOLUTE 4 (to 4) | 000080  LOAD_CONST 0 (None) | 000082  RETURN_VALUE | 
def n_f3(items, g):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 56; 78 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  POP_JUMP_IF_FALSE 74 (to 74) | 000004  SETUP_FINALLY 10 (to 16) | 000006  LOAD_FAST 1 (g) | 000008  CALL_FUNCTION 0 | 000010  POP_TOP | 000012  POP_BLOCK | 000014  JUMP_FORWARD 50 (to 66) | 000016  DUP_TOP | 000018  LOAD_GLOBAL 0 (ValueError) | 000020  COMPARE_OP 10 (exception match) | 000022  POP_JUMP_IF_FALSE 64 (to 64) | 000024  POP_TOP | 000026  STORE_FAST 2 (e) | 000028  POP_TOP | 000030  SETUP_FINALLY 20 (to 52) | 000032  LOAD_GLOBAL 1 (h) | 000034  LOAD_FAST 2 (e) | 000036  CALL_FUNCTION 1 | 000038  POP_TOP | 000040  POP_BLOCK | 000042  POP_EXCEPT | 000044  CALL_FINALLY 6 (to 52) | 000046  JUMP_ABSOLUTE 74 (to 74) | 000048  POP_BLOCK | 000050  BEGIN_FINALLY | 000052  LOAD_CONST 0 (None) | 000054  STORE_FAST 2 (e) | 000056  DELETE_FAST 2 (e) | 000058  END_FINALLY | 000060  POP_EXCEPT | 000062  JUMP_FORWARD 2 (to 66) | 000064  END_FINALLY | 000066  LOAD_GLOBAL 2 (k) | 000068  CALL_FUNCTION 0 | 000070  POP_TOP | 000072  JUMP_ABSOLUTE 0 (to 0) | 000074  LOAD_CONST 0 (None) | 000076  RETURN_VALUE | 
def n_f4(g):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 65; 78 code bytes
    # 000000  SETUP_FINALLY 66 (to 68) | 000002  SETUP_FINALLY 12 (to 16) | 000004  LOAD_FAST 0 (g) | 000006  CALL_FUNCTION 0 | 000008  POP_BLOCK | 000010  POP_BLOCK | 000012  CALL_FINALLY 54 (to 68) | 000014  RETURN_VALUE | 000016  DUP_TOP | 000018  LOAD_GLOBAL 0 (ValueError) | 000020  LOAD_GLOBAL 1 (KeyError) | 000022  BUILD_TUPLE 2 | 000024  COMPARE_OP 10 (exception match) | 000026  POP_JUMP_IF_FALSE 62 (to 62) | 000028  POP_TOP | 000030  STORE_FAST 1 (exc) | 000032  POP_TOP | 000034  SETUP_FINALLY 14 (to 50) | 000036  LOAD_GLOBAL 2 (RuntimeError) | 000038  LOAD_FAST 1 (exc) | 000040  CALL_FUNCTION 1 | 000042  LOAD_FAST 1 (exc) | 000044  RAISE_VARARGS 2 | 000046  POP_BLOCK | 000048  BEGIN_FINALLY | 000050  LOAD_CONST 0 (None) | 000052  STORE_FAST 1 (exc) | 000054  DELETE_FAST 1 (exc) | 000056  END_FINALLY | 000058  POP_EXCEPT | 000060  JUMP_FORWARD 2 (to 64) | 000062  END_FINALLY | 000064  POP_BLOCK | 000066  BEGIN_FINALLY | 000068  LOAD_CONST 0 (None) | 000070  STORE_FAST 0 (g) | 000072  END_FINALLY | 000074  LOAD_CONST 0 (None) | 000076  RETURN_VALUE | 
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
