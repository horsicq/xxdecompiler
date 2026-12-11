# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    with x as y:
        return y.read()
def w_a(x):
    with x:
        return 1
def w_b(x, y):
    with x as f:
        with y as g:
            return f.read()
def w_c(x):
    for i in x:
        with i:
            return i
def v_c(x):
    for i in x:
        with i:
            return i
def v_d(x):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # legacy loop and protected block interleaving is not proven
    ...
    # CPython 3.7, first line 25; 36 code bytes
    # 000000  LOAD_FAST 0 (x) | 000002  SETUP_WITH 22 (to 26) | 000004  POP_TOP | 000006  SETUP_LOOP 14 (to 22) | 000008  LOAD_FAST 0 (x) | 000010  GET_ITER | 000012  FOR_ITER 6 (to 20) | 000014  STORE_FAST 1 (i) | 000016  LOAD_FAST 1 (i) | 000018  RETURN_VALUE | 000020  POP_BLOCK | 000022  POP_BLOCK | 000024  LOAD_CONST 0 (None) | 000026  WITH_CLEANUP_START | 000028  WITH_CLEANUP_FINISH | 000030  END_FINALLY | 000032  LOAD_CONST 0 (None) | 000034  RETURN_VALUE | 
def v_e(x):
    for i in x:
        with i:
            return 1
def v_f(x):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # legacy loop and protected block interleaving is not proven
    ...
    # CPython 3.7, first line 35; 36 code bytes
    # 000000  LOAD_FAST 0 (x) | 000002  SETUP_WITH 22 (to 26) | 000004  POP_TOP | 000006  SETUP_LOOP 14 (to 22) | 000008  LOAD_FAST 0 (x) | 000010  GET_ITER | 000012  FOR_ITER 6 (to 20) | 000014  STORE_FAST 1 (i) | 000016  LOAD_CONST 1 (2) | 000018  RETURN_VALUE | 000020  POP_BLOCK | 000022  POP_BLOCK | 000024  LOAD_CONST 0 (None) | 000026  WITH_CLEANUP_START | 000028  WITH_CLEANUP_FINISH | 000030  END_FINALLY | 000032  LOAD_CONST 0 (None) | 000034  RETURN_VALUE | 
def v_g(x, y):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # legacy loop and protected block interleaving is not proven
    ...
    # CPython 3.7, first line 40; 70 code bytes
    # 000000  LOAD_FAST 0 (x) | 000002  SETUP_WITH 56 (to 60) | 000004  POP_TOP | 000006  SETUP_LOOP 48 (to 56) | 000008  LOAD_FAST 1 (y) | 000010  GET_ITER | 000012  FOR_ITER 40 (to 54) | 000014  STORE_FAST 2 (i) | 000016  LOAD_FAST 2 (i) | 000018  SETUP_WITH 26 (to 46) | 000020  STORE_FAST 3 (k) | 000022  SETUP_LOOP 18 (to 42) | 000024  LOAD_FAST 3 (k) | 000026  GET_ITER | 000028  FOR_ITER 10 (to 40) | 000030  STORE_FAST 4 (j) | 000032  LOAD_FAST 4 (j) | 000034  LOAD_FAST 3 (k) | 000036  BUILD_TUPLE 2 | 000038  RETURN_VALUE | 000040  POP_BLOCK | 000042  POP_BLOCK | 000044  LOAD_CONST 0 (None) | 000046  WITH_CLEANUP_START | 000048  WITH_CLEANUP_FINISH | 000050  END_FINALLY | 000052  JUMP_ABSOLUTE 12 (to 12) | 000054  POP_BLOCK | 000056  POP_BLOCK | 000058  LOAD_CONST 0 (None) | 000060  WITH_CLEANUP_START | 000062  WITH_CLEANUP_FINISH | 000064  END_FINALLY | 000066  LOAD_CONST 0 (None) | 000068  RETURN_VALUE | 
def v_h(x):
    with x:
        f(x)
        return 3
def v_k(x):
    with x:
        try:
            return f(x)
        except ValueError:
            pass
def v_m(x):
    try:
        with x:
            return f(x)
    finally:
        print()
def v_n(x):
    with x:
        return a < b < c
def v_p(x):
    for i in x:
        with i:
            return a < b < c
def v_q(x):
    # FALLBACK code object 15; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.7, first line 75; 40 code bytes
    # 000000  SETUP_LOOP 34 (to 36) | 000002  LOAD_FAST 0 (x) | 000004  POP_JUMP_IF_FALSE 34 (to 34) | 000006  LOAD_FAST 0 (x) | 000008  SETUP_WITH 16 (to 26) | 000010  POP_TOP | 000012  LOAD_FAST 0 (x) | 000014  POP_JUMP_IF_FALSE 20 (to 20) | 000016  LOAD_CONST 1 (4) | 000018  RETURN_VALUE | 000020  BREAK_LOOP | 000022  POP_BLOCK | 000024  LOAD_CONST 0 (None) | 000026  WITH_CLEANUP_START | 000028  WITH_CLEANUP_FINISH | 000030  END_FINALLY | 000032  JUMP_ABSOLUTE 2 (to 2) | 000034  POP_BLOCK | 000036  LOAD_CONST 0 (None) | 000038  RETURN_VALUE | 
