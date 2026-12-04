# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 3; 56 code bytes
    # 000000  SETUP_FINALLY 8 (to 10) | 000002  LOAD_FAST 0 (x) | 000004  CALL_FUNCTION 0 | 000006  POP_BLOCK | 000008  RETURN_VALUE | 000010  DUP_TOP | 000012  LOAD_GLOBAL 0 (ValueError) | 000014  COMPARE_OP 10 (exception match) | 000016  POP_JUMP_IF_FALSE 50 (to 50) | 000018  POP_TOP | 000020  STORE_FAST 1 (e) | 000022  POP_TOP | 000024  SETUP_FINALLY 12 (to 38) | 000026  LOAD_FAST 1 (e) | 000028  ROT_FOUR | 000030  POP_BLOCK | 000032  POP_EXCEPT | 000034  CALL_FINALLY 2 (to 38) | 000036  RETURN_VALUE | 000038  LOAD_CONST 0 (None) | 000040  STORE_FAST 1 (e) | 000042  DELETE_FAST 1 (e) | 000044  END_FINALLY | 000046  POP_EXCEPT | 000048  JUMP_FORWARD 2 (to 52) | 000050  END_FINALLY | 000052  LOAD_CONST 0 (None) | 000054  RETURN_VALUE | 
