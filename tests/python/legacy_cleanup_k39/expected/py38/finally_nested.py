# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.8, first line 3; 42 code bytes
    # 000000  SETUP_FINALLY 26 (to 28) | 000002  SETUP_FINALLY 10 (to 14) | 000004  LOAD_FAST 0 (x) | 000006  CALL_FUNCTION 0 | 000008  POP_TOP | 000010  POP_BLOCK | 000012  BEGIN_FINALLY | 000014  LOAD_FAST 0 (x) | 000016  LOAD_METHOD 1 (flush) | 000018  CALL_METHOD 0 | 000020  POP_TOP | 000022  END_FINALLY | 000024  POP_BLOCK | 000026  BEGIN_FINALLY | 000028  LOAD_FAST 0 (x) | 000030  LOAD_METHOD 0 (close) | 000032  CALL_METHOD 0 | 000034  POP_TOP | 000036  END_FINALLY | 000038  LOAD_CONST 0 (None) | 000040  RETURN_VALUE | 
