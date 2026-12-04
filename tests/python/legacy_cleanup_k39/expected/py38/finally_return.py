# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 3; 26 code bytes
    # 000000  SETUP_FINALLY 10 (to 12) | 000002  LOAD_FAST 0 (x) | 000004  CALL_FUNCTION 0 | 000006  POP_BLOCK | 000008  CALL_FINALLY 2 (to 12) | 000010  RETURN_VALUE | 000012  LOAD_FAST 0 (x) | 000014  LOAD_METHOD 0 (close) | 000016  CALL_METHOD 0 | 000018  POP_TOP | 000020  END_FINALLY | 000022  LOAD_CONST 0 (None) | 000024  RETURN_VALUE | 
