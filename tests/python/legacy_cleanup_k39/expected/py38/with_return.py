# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 3; 34 code bytes
    # 000000  LOAD_FAST 0 (x) | 000002  SETUP_WITH 20 (to 24) | 000004  POP_TOP | 000006  LOAD_FAST 0 (x) | 000008  CALL_FUNCTION 0 | 000010  POP_BLOCK | 000012  ROT_TWO | 000014  BEGIN_FINALLY | 000016  WITH_CLEANUP_START | 000018  WITH_CLEANUP_FINISH | 000020  POP_FINALLY 0 | 000022  RETURN_VALUE | 000024  WITH_CLEANUP_START | 000026  WITH_CLEANUP_FINISH | 000028  END_FINALLY | 000030  LOAD_CONST 0 (None) | 000032  RETURN_VALUE | 
