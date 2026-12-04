# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 3; 38 code bytes
    # 000000  SETUP_FINALLY 22 (to 24) | 000002  LOAD_FAST 0 (x) | 000004  POP_JUMP_IF_FALSE 14 (to 14) | 000006  POP_BLOCK | 000008  CALL_FINALLY 14 (to 24) | 000010  LOAD_CONST 1 (1) | 000012  RETURN_VALUE | 000014  LOAD_FAST 0 (x) | 000016  CALL_FUNCTION 0 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  BEGIN_FINALLY | 000024  LOAD_FAST 0 (x) | 000026  LOAD_METHOD 0 (close) | 000028  CALL_METHOD 0 | 000030  POP_TOP | 000032  END_FINALLY | 000034  LOAD_CONST 0 (None) | 000036  RETURN_VALUE | 
