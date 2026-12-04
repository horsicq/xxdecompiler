# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 3; 24 code bytes
    # 000000  SETUP_FINALLY 8 (to 10) | 000002  POP_BLOCK | 000004  CALL_FINALLY 4 (to 10) | 000006  LOAD_CONST 1 (7) | 000008  RETURN_VALUE | 000010  LOAD_FAST 0 (x) | 000012  LOAD_METHOD 0 (close) | 000014  CALL_METHOD 0 | 000016  POP_TOP | 000018  END_FINALLY | 000020  LOAD_CONST 0 (None) | 000022  RETURN_VALUE | 
