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
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 27; 38 code bytes
    # 000000  SETUP_FINALLY 20 (to 22) | 000002  LOAD_FAST 0 (f) | 000004  CALL_FUNCTION 0 | 000006  POP_BLOCK | 000008  LOAD_FAST 0 (f) | 000010  POP_JUMP_IF_FALSE 18 (to 18) | 000012  LOAD_GLOBAL 0 (g) | 000014  CALL_FUNCTION 0 | 000016  POP_TOP | 000018  RETURN_VALUE | 000020  JUMP_FORWARD 12 (to 34) | 000022  LOAD_FAST 0 (f) | 000024  POP_JUMP_IF_FALSE 32 (to 32) | 000026  LOAD_GLOBAL 0 (g) | 000028  CALL_FUNCTION 0 | 000030  POP_TOP | 000032  RERAISE | 000034  LOAD_CONST 0 (None) | 000036  RETURN_VALUE | 
def handled(f):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 34; 70 code bytes
    # 000000  SETUP_FINALLY 56 (to 58) | 000002  SETUP_FINALLY 16 (to 20) | 000004  LOAD_FAST 0 (f) | 000006  CALL_FUNCTION 0 | 000008  POP_BLOCK | 000010  POP_BLOCK | 000012  LOAD_GLOBAL 0 (g) | 000014  CALL_FUNCTION 0 | 000016  POP_TOP | 000018  RETURN_VALUE | 000020  DUP_TOP | 000022  LOAD_GLOBAL 1 (KeyError) | 000024  JUMP_IF_NOT_EXC_MATCH 46 (to 46) | 000026  POP_TOP | 000028  POP_TOP | 000030  POP_TOP | 000032  POP_EXCEPT | 000034  POP_BLOCK | 000036  LOAD_GLOBAL 0 (g) | 000038  CALL_FUNCTION 0 | 000040  POP_TOP | 000042  LOAD_CONST 0 (None) | 000044  RETURN_VALUE | 000046  RERAISE | 000048  POP_BLOCK | 000050  LOAD_GLOBAL 0 (g) | 000052  CALL_FUNCTION 0 | 000054  POP_TOP | 000056  JUMP_FORWARD 8 (to 66) | 000058  LOAD_GLOBAL 0 (g) | 000060  CALL_FUNCTION 0 | 000062  POP_TOP | 000064  RERAISE | 000066  LOAD_CONST 0 (None) | 000068  RETURN_VALUE | 
def nested(f):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 42; 56 code bytes
    # 000000  SETUP_FINALLY 42 (to 44) | 000002  SETUP_FINALLY 22 (to 26) | 000004  LOAD_FAST 0 (f) | 000006  CALL_FUNCTION 0 | 000008  POP_BLOCK | 000010  LOAD_GLOBAL 0 (g) | 000012  CALL_FUNCTION 0 | 000014  POP_TOP | 000016  POP_BLOCK | 000018  LOAD_GLOBAL 1 (h) | 000020  CALL_FUNCTION 0 | 000022  POP_TOP | 000024  RETURN_VALUE | 000026  LOAD_GLOBAL 0 (g) | 000028  CALL_FUNCTION 0 | 000030  POP_TOP | 000032  RERAISE | 000034  POP_BLOCK | 000036  LOAD_GLOBAL 1 (h) | 000038  CALL_FUNCTION 0 | 000040  POP_TOP | 000042  JUMP_FORWARD 8 (to 52) | 000044  LOAD_GLOBAL 1 (h) | 000046  CALL_FUNCTION 0 | 000048  POP_TOP | 000050  RERAISE | 000052  LOAD_CONST 0 (None) | 000054  RETURN_VALUE | 
def in_loop(items):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 51; 42 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 32 (to 38) | 000006  STORE_FAST 1 (f) | 000008  SETUP_FINALLY 18 (to 28) | 000010  LOAD_FAST 1 (f) | 000012  CALL_FUNCTION 0 | 000014  POP_BLOCK | 000016  LOAD_GLOBAL 0 (g) | 000018  CALL_FUNCTION 0 | 000020  POP_TOP | 000022  ROT_TWO | 000024  POP_TOP | 000026  RETURN_VALUE | 000028  LOAD_GLOBAL 0 (g) | 000030  CALL_FUNCTION 0 | 000032  POP_TOP | 000034  RERAISE | 000036  JUMP_ABSOLUTE 4 (to 4) | 000038  LOAD_CONST 0 (None) | 000040  RETURN_VALUE | 
def returns_in_final(f):
    try:
        f()
    finally:
        return g()
def in_with(cm, f):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # cleanup suite or pending exit is not representable
    ...
    # CPython 3.9, first line 64; 78 code bytes
    # 000000  LOAD_FAST 0 (cm) | 000002  SETUP_WITH 54 (to 58) | 000004  POP_TOP | 000006  SETUP_FINALLY 28 (to 36) | 000008  LOAD_FAST 1 (f) | 000010  CALL_FUNCTION 0 | 000012  POP_BLOCK | 000014  LOAD_GLOBAL 0 (g) | 000016  CALL_FUNCTION 0 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  ROT_TWO | 000024  LOAD_CONST 0 (None) | 000026  DUP_TOP | 000028  DUP_TOP | 000030  CALL_FUNCTION 3 | 000032  POP_TOP | 000034  RETURN_VALUE | 000036  LOAD_GLOBAL 0 (g) | 000038  CALL_FUNCTION 0 | 000040  POP_TOP | 000042  RERAISE | 000044  POP_BLOCK | 000046  LOAD_CONST 0 (None) | 000048  DUP_TOP | 000050  DUP_TOP | 000052  CALL_FUNCTION 3 | 000054  POP_TOP | 000056  JUMP_FORWARD 16 (to 74) | 000058  WITH_EXCEPT_START | 000060  POP_JUMP_IF_TRUE 64 (to 64) | 000062  RERAISE | 000064  POP_TOP | 000066  POP_TOP | 000068  POP_TOP | 000070  POP_EXCEPT | 000072  POP_TOP | 000074  LOAD_CONST 0 (None) | 000076  RETURN_VALUE | 
def two(f, flag):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # 3.9 finally copy ends in an explicit return None of the protected body
    ...
    # CPython 3.9, first line 71; 44 code bytes
    # 000000  SETUP_FINALLY 30 (to 32) | 000002  LOAD_FAST 1 (flag) | 000004  POP_JUMP_IF_FALSE 20 (to 20) | 000006  LOAD_FAST 0 (f) | 000008  CALL_FUNCTION 0 | 000010  POP_BLOCK | 000012  LOAD_GLOBAL 0 (g) | 000014  CALL_FUNCTION 0 | 000016  POP_TOP | 000018  RETURN_VALUE | 000020  POP_BLOCK | 000022  LOAD_GLOBAL 0 (g) | 000024  CALL_FUNCTION 0 | 000026  POP_TOP | 000028  LOAD_CONST 0 (None) | 000030  RETURN_VALUE | 000032  LOAD_GLOBAL 0 (g) | 000034  CALL_FUNCTION 0 | 000036  POP_TOP | 000038  RERAISE | 000040  LOAD_CONST 0 (None) | 000042  RETURN_VALUE | 
def gen(f):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # 3.9 finally copy ends in an explicit return None of the protected body
    ...
    if False:
        yield None
    # CPython 3.9, first line 79; 34 code bytes
    # 000000  SETUP_FINALLY 20 (to 22) | 000002  LOAD_FAST 0 (f) | 000004  CALL_FUNCTION 0 | 000006  YIELD_VALUE | 000008  POP_TOP | 000010  POP_BLOCK | 000012  LOAD_GLOBAL 0 (g) | 000014  CALL_FUNCTION 0 | 000016  POP_TOP | 000018  LOAD_CONST 0 (None) | 000020  RETURN_VALUE | 000022  LOAD_GLOBAL 0 (g) | 000024  CALL_FUNCTION 0 | 000026  POP_TOP | 000028  RERAISE | 000030  LOAD_CONST 0 (None) | 000032  RETURN_VALUE | 
def mid_return(loop):
    try:
        x = f()
        if not x:
            return None
        g(x)
    finally:
        h()
    return None
