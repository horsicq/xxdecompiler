# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K87 fixture: for loops whose body is a try statement that always returns\x0a(compile only).'
def first_ok(items):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.8, first line 7; 44 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 34 (to 40) | 000006  STORE_FAST 1 (item) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (item) | 000012  LOAD_ATTR 0 (value) | 000014  POP_BLOCK | 000016  ROT_TWO | 000018  POP_TOP | 000020  RETURN_VALUE | 000022  POP_TOP | 000024  POP_TOP | 000026  POP_TOP | 000028  POP_EXCEPT | 000030  POP_TOP | 000032  LOAD_CONST 0 (None) | 000034  RETURN_VALUE | 000036  END_FINALLY | 000038  JUMP_ABSOLUTE 4 (to 4) | 000040  LOAD_CONST 1 (False) | 000042  RETURN_VALUE | 
def first_logged(items, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.8, first line 16; 62 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 44 (to 50) | 000006  STORE_FAST 2 (item) | 000008  LOAD_FAST 1 (log) | 000010  LOAD_METHOD 0 (append) | 000012  LOAD_FAST 2 (item) | 000014  CALL_METHOD 1 | 000016  POP_TOP | 000018  SETUP_FINALLY 12 (to 32) | 000020  LOAD_FAST 2 (item) | 000022  LOAD_ATTR 1 (value) | 000024  POP_BLOCK | 000026  ROT_TWO | 000028  POP_TOP | 000030  RETURN_VALUE | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_TOP | 000038  POP_EXCEPT | 000040  POP_TOP | 000042  LOAD_CONST 0 (None) | 000044  RETURN_VALUE | 000046  END_FINALLY | 000048  JUMP_ABSOLUTE 4 (to 4) | 000050  LOAD_FAST 1 (log) | 000052  LOAD_METHOD 2 (clear) | 000054  CALL_METHOD 0 | 000056  POP_TOP | 000058  LOAD_CONST 0 (None) | 000060  RETURN_VALUE | 
def first_size(items):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.8, first line 26; 50 code bytes
    # 000000  LOAD_CONST 1 (0) | 000002  STORE_FAST 1 (total) | 000004  LOAD_FAST 0 (items) | 000006  GET_ITER | 000008  FOR_ITER 36 (to 46) | 000010  STORE_FAST 2 (item) | 000012  SETUP_FINALLY 14 (to 28) | 000014  LOAD_GLOBAL 0 (len) | 000016  LOAD_FAST 2 (item) | 000018  CALL_FUNCTION 1 | 000020  POP_BLOCK | 000022  ROT_TWO | 000024  POP_TOP | 000026  RETURN_VALUE | 000028  POP_TOP | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_EXCEPT | 000036  POP_TOP | 000038  LOAD_CONST 2 (-1) | 000040  RETURN_VALUE | 000042  END_FINALLY | 000044  JUMP_ABSOLUTE 8 (to 8) | 000046  LOAD_FAST 1 (total) | 000048  RETURN_VALUE | 
