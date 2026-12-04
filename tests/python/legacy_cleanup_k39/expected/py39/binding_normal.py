# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.9, first line 3; 60 code bytes
    # 000000  SETUP_FINALLY 10 (to 12) | 000002  LOAD_FAST 0 (x) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  POP_BLOCK | 000010  JUMP_FORWARD 44 (to 56) | 000012  DUP_TOP | 000014  LOAD_GLOBAL 0 (ValueError) | 000016  JUMP_IF_NOT_EXC_MATCH 54 (to 54) | 000018  POP_TOP | 000020  STORE_FAST 1 (e) | 000022  POP_TOP | 000024  SETUP_FINALLY 20 (to 46) | 000026  LOAD_FAST 0 (x) | 000028  LOAD_FAST 1 (e) | 000030  CALL_FUNCTION 1 | 000032  POP_TOP | 000034  POP_BLOCK | 000036  POP_EXCEPT | 000038  LOAD_CONST 0 (None) | 000040  STORE_FAST 1 (e) | 000042  DELETE_FAST 1 (e) | 000044  JUMP_FORWARD 10 (to 56) | 000046  LOAD_CONST 0 (None) | 000048  STORE_FAST 1 (e) | 000050  DELETE_FAST 1 (e) | 000052  RERAISE | 000054  RERAISE | 000056  LOAD_CONST 0 (None) | 000058  RETURN_VALUE | 
