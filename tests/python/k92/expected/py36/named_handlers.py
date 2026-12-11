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
    for x in items:
        try:
            g(x)
        except ValueError as e:
            h(e)
        except KeyError:
            pass
        else:
            k()
    return None
def n_f2(items, g):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # legacy CONTINUE_LOOP does not unwind proven blocks of its loop
    ...
    # CPython 3.6, first line 47; 82 code bytes
    # 000000  SETUP_LOOP 76 (to 78) | 000002  LOAD_FAST 0 (items) | 000004  GET_ITER | 000006  FOR_ITER 68 (to 76) | 000008  STORE_FAST 2 (x) | 000010  SETUP_EXCEPT 12 (to 24) | 000012  LOAD_FAST 1 (g) | 000014  LOAD_FAST 2 (x) | 000016  CALL_FUNCTION 1 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  JUMP_FORWARD 44 (to 68) | 000024  DUP_TOP | 000026  LOAD_GLOBAL 0 (ValueError) | 000028  COMPARE_OP 10 (exception match) | 000030  POP_JUMP_IF_FALSE 66 (to 66) | 000032  POP_TOP | 000034  STORE_FAST 3 (e) | 000036  POP_TOP | 000038  SETUP_FINALLY 16 (to 56) | 000040  LOAD_GLOBAL 1 (h) | 000042  LOAD_FAST 3 (e) | 000044  CALL_FUNCTION 1 | 000046  POP_TOP | 000048  CONTINUE_LOOP 6 (to 6) | 000050  POP_BLOCK | 000052  POP_EXCEPT | 000054  LOAD_CONST 0 (None) | 000056  LOAD_CONST 0 (None) | 000058  STORE_FAST 3 (e) | 000060  DELETE_FAST 3 (e) | 000062  END_FINALLY | 000064  JUMP_FORWARD 2 (to 68) | 000066  END_FINALLY | 000068  LOAD_GLOBAL 2 (k) | 000070  CALL_FUNCTION 0 | 000072  POP_TOP | 000074  JUMP_ABSOLUTE 6 (to 6) | 000076  POP_BLOCK | 000078  LOAD_CONST 0 (None) | 000080  RETURN_VALUE | 
def n_f3(items, g):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # legacy loop break still owns a protected or saved handler block
    ...
    # CPython 3.6, first line 56; 76 code bytes
    # 000000  SETUP_LOOP 70 (to 72) | 000002  LOAD_FAST 0 (items) | 000004  POP_JUMP_IF_FALSE 70 (to 70) | 000006  SETUP_EXCEPT 10 (to 18) | 000008  LOAD_FAST 1 (g) | 000010  CALL_FUNCTION 0 | 000012  POP_TOP | 000014  POP_BLOCK | 000016  JUMP_FORWARD 44 (to 62) | 000018  DUP_TOP | 000020  LOAD_GLOBAL 0 (ValueError) | 000022  COMPARE_OP 10 (exception match) | 000024  POP_JUMP_IF_FALSE 60 (to 60) | 000026  POP_TOP | 000028  STORE_FAST 2 (e) | 000030  POP_TOP | 000032  SETUP_FINALLY 16 (to 50) | 000034  LOAD_GLOBAL 1 (h) | 000036  LOAD_FAST 2 (e) | 000038  CALL_FUNCTION 1 | 000040  POP_TOP | 000042  BREAK_LOOP | 000044  POP_BLOCK | 000046  POP_EXCEPT | 000048  LOAD_CONST 0 (None) | 000050  LOAD_CONST 0 (None) | 000052  STORE_FAST 2 (e) | 000054  DELETE_FAST 2 (e) | 000056  END_FINALLY | 000058  JUMP_FORWARD 2 (to 62) | 000060  END_FINALLY | 000062  LOAD_GLOBAL 2 (k) | 000064  CALL_FUNCTION 0 | 000066  POP_TOP | 000068  JUMP_ABSOLUTE 2 (to 2) | 000070  POP_BLOCK | 000072  LOAD_CONST 0 (None) | 000074  RETURN_VALUE | 
def n_f4(g):
    try:
        return g()
    except (ValueError, KeyError) as exc:
        raise RuntimeError(exc) from exc
    finally:
        g = None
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
