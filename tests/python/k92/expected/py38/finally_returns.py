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
    # CPython 3.8, first line 27; 28 code bytes
    # 000000  SETUP_FINALLY 10 (to 12) | 000002  LOAD_FAST 0 (f) | 000004  CALL_FUNCTION 0 | 000006  POP_BLOCK | 000008  CALL_FINALLY 2 (to 12) | 000010  RETURN_VALUE | 000012  LOAD_FAST 0 (f) | 000014  POP_JUMP_IF_FALSE 22 (to 22) | 000016  LOAD_GLOBAL 0 (g) | 000018  CALL_FUNCTION 0 | 000020  POP_TOP | 000022  END_FINALLY | 000024  LOAD_CONST 0 (None) | 000026  RETURN_VALUE | 
def handled(f):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 34; 58 code bytes
    # 000000  SETUP_FINALLY 44 (to 46) | 000002  SETUP_FINALLY 12 (to 16) | 000004  LOAD_FAST 0 (f) | 000006  CALL_FUNCTION 0 | 000008  POP_BLOCK | 000010  POP_BLOCK | 000012  CALL_FINALLY 32 (to 46) | 000014  RETURN_VALUE | 000016  DUP_TOP | 000018  LOAD_GLOBAL 1 (KeyError) | 000020  COMPARE_OP 10 (exception match) | 000022  POP_JUMP_IF_FALSE 40 (to 40) | 000024  POP_TOP | 000026  POP_TOP | 000028  POP_TOP | 000030  POP_EXCEPT | 000032  POP_BLOCK | 000034  CALL_FINALLY 10 (to 46) | 000036  LOAD_CONST 0 (None) | 000038  RETURN_VALUE | 000040  END_FINALLY | 000042  POP_BLOCK | 000044  BEGIN_FINALLY | 000046  LOAD_GLOBAL 0 (g) | 000048  CALL_FUNCTION 0 | 000050  POP_TOP | 000052  END_FINALLY | 000054  LOAD_CONST 0 (None) | 000056  RETURN_VALUE | 
def nested(f):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 42; 42 code bytes
    # 000000  SETUP_FINALLY 28 (to 30) | 000002  SETUP_FINALLY 14 (to 18) | 000004  LOAD_FAST 0 (f) | 000006  CALL_FUNCTION 0 | 000008  POP_BLOCK | 000010  CALL_FINALLY 6 (to 18) | 000012  POP_BLOCK | 000014  CALL_FINALLY 14 (to 30) | 000016  RETURN_VALUE | 000018  LOAD_GLOBAL 1 (g) | 000020  CALL_FUNCTION 0 | 000022  POP_TOP | 000024  END_FINALLY | 000026  POP_BLOCK | 000028  BEGIN_FINALLY | 000030  LOAD_GLOBAL 0 (h) | 000032  CALL_FUNCTION 0 | 000034  POP_TOP | 000036  END_FINALLY | 000038  LOAD_CONST 0 (None) | 000040  RETURN_VALUE | 
def in_loop(items):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 51; 38 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 28 (to 34) | 000006  STORE_FAST 1 (f) | 000008  SETUP_FINALLY 14 (to 24) | 000010  LOAD_FAST 1 (f) | 000012  CALL_FUNCTION 0 | 000014  POP_BLOCK | 000016  CALL_FINALLY 6 (to 24) | 000018  ROT_TWO | 000020  POP_TOP | 000022  RETURN_VALUE | 000024  LOAD_GLOBAL 0 (g) | 000026  CALL_FUNCTION 0 | 000028  POP_TOP | 000030  END_FINALLY | 000032  JUMP_ABSOLUTE 4 (to 4) | 000034  LOAD_CONST 0 (None) | 000036  RETURN_VALUE | 
def returns_in_final(f):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 58; 30 code bytes
    # 000000  LOAD_CONST 0 (None) | 000002  SETUP_FINALLY 10 (to 14) | 000004  LOAD_FAST 0 (f) | 000006  CALL_FUNCTION 0 | 000008  POP_TOP | 000010  POP_BLOCK | 000012  BEGIN_FINALLY | 000014  LOAD_GLOBAL 0 (g) | 000016  CALL_FUNCTION 0 | 000018  POP_FINALLY 1 | 000020  ROT_TWO | 000022  POP_TOP | 000024  RETURN_VALUE | 000026  END_FINALLY | 000028  POP_TOP | 
def in_with(cm, f):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 64; 52 code bytes
    # 000000  LOAD_FAST 0 (cm) | 000002  SETUP_WITH 38 (to 42) | 000004  POP_TOP | 000006  SETUP_FINALLY 22 (to 30) | 000008  LOAD_FAST 1 (f) | 000010  CALL_FUNCTION 0 | 000012  POP_BLOCK | 000014  CALL_FINALLY 14 (to 30) | 000016  POP_BLOCK | 000018  ROT_TWO | 000020  BEGIN_FINALLY | 000022  WITH_CLEANUP_START | 000024  WITH_CLEANUP_FINISH | 000026  POP_FINALLY 0 | 000028  RETURN_VALUE | 000030  LOAD_GLOBAL 0 (g) | 000032  CALL_FUNCTION 0 | 000034  POP_TOP | 000036  END_FINALLY | 000038  POP_BLOCK | 000040  BEGIN_FINALLY | 000042  WITH_CLEANUP_START | 000044  WITH_CLEANUP_FINISH | 000046  END_FINALLY | 000048  LOAD_CONST 0 (None) | 000050  RETURN_VALUE | 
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
