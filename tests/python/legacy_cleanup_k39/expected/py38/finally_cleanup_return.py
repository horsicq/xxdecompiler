# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 3; 32 code bytes
    # 000000  LOAD_CONST 0 (None) | 000002  SETUP_FINALLY 10 (to 14) | 000004  LOAD_FAST 0 (x) | 000006  CALL_FUNCTION 0 | 000008  POP_TOP | 000010  POP_BLOCK | 000012  BEGIN_FINALLY | 000014  LOAD_FAST 0 (x) | 000016  LOAD_METHOD 0 (close) | 000018  CALL_METHOD 0 | 000020  POP_FINALLY 1 | 000022  ROT_TWO | 000024  POP_TOP | 000026  RETURN_VALUE | 000028  END_FINALLY | 000030  POP_TOP | 
