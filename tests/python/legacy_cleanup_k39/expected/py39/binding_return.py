# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.9, first line 3; 54 code bytes
    # 000000  SETUP_FINALLY 8 (to 10) | 000002  LOAD_FAST 0 (x) | 000004  CALL_FUNCTION 0 | 000006  POP_BLOCK | 000008  RETURN_VALUE | 000010  DUP_TOP | 000012  LOAD_GLOBAL 0 (ValueError) | 000014  JUMP_IF_NOT_EXC_MATCH 48 (to 48) | 000016  POP_TOP | 000018  STORE_FAST 1 (e) | 000020  POP_TOP | 000022  SETUP_FINALLY 16 (to 40) | 000024  LOAD_FAST 1 (e) | 000026  POP_BLOCK | 000028  ROT_FOUR | 000030  POP_EXCEPT | 000032  LOAD_CONST 0 (None) | 000034  STORE_FAST 1 (e) | 000036  DELETE_FAST 1 (e) | 000038  RETURN_VALUE | 000040  LOAD_CONST 0 (None) | 000042  STORE_FAST 1 (e) | 000044  DELETE_FAST 1 (e) | 000046  RERAISE | 000048  RERAISE | 000050  LOAD_CONST 0 (None) | 000052  RETURN_VALUE | 
