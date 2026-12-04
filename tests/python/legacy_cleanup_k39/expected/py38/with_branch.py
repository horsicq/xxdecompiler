# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 3; 44 code bytes
    # 000000  LOAD_FAST 0 (x) | 000002  SETUP_WITH 30 (to 34) | 000004  POP_TOP | 000006  LOAD_FAST 0 (x) | 000008  POP_JUMP_IF_FALSE 24 (to 24) | 000010  POP_BLOCK | 000012  BEGIN_FINALLY | 000014  WITH_CLEANUP_START | 000016  WITH_CLEANUP_FINISH | 000018  POP_FINALLY 0 | 000020  LOAD_CONST 1 (1) | 000022  RETURN_VALUE | 000024  LOAD_FAST 0 (x) | 000026  CALL_FUNCTION 0 | 000028  POP_TOP | 000030  POP_BLOCK | 000032  BEGIN_FINALLY | 000034  WITH_CLEANUP_START | 000036  WITH_CLEANUP_FINISH | 000038  END_FINALLY | 000040  LOAD_CONST 0 (None) | 000042  RETURN_VALUE | 
