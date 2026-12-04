# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 3; 42 code bytes
    # 000000  SETUP_FINALLY 22 (to 24) | 000002  LOAD_FAST 0 (x) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  POP_BLOCK | 000010  LOAD_FAST 0 (x) | 000012  POP_JUMP_IF_FALSE 38 (to 38) | 000014  LOAD_FAST 0 (x) | 000016  LOAD_METHOD 0 (close) | 000018  CALL_METHOD 0 | 000020  POP_TOP | 000022  JUMP_FORWARD 14 (to 38) | 000024  LOAD_FAST 0 (x) | 000026  POP_JUMP_IF_FALSE 36 (to 36) | 000028  LOAD_FAST 0 (x) | 000030  LOAD_METHOD 0 (close) | 000032  CALL_METHOD 0 | 000034  POP_TOP | 000036  RERAISE | 000038  LOAD_CONST 0 (None) | 000040  RETURN_VALUE | 
