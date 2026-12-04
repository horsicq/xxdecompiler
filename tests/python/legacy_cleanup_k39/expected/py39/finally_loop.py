# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 3; 44 code bytes
    # 000000  LOAD_FAST 0 (x) | 000002  GET_ITER | 000004  FOR_ITER 34 (to 40) | 000006  STORE_FAST 1 (y) | 000008  SETUP_FINALLY 18 (to 28) | 000010  LOAD_FAST 1 (y) | 000012  CALL_FUNCTION 0 | 000014  POP_TOP | 000016  POP_BLOCK | 000018  LOAD_FAST 1 (y) | 000020  LOAD_METHOD 0 (close) | 000022  CALL_METHOD 0 | 000024  POP_TOP | 000026  JUMP_ABSOLUTE 4 (to 4) | 000028  LOAD_FAST 1 (y) | 000030  LOAD_METHOD 0 (close) | 000032  CALL_METHOD 0 | 000034  POP_TOP | 000036  RERAISE | 000038  JUMP_ABSOLUTE 4 (to 4) | 000040  LOAD_CONST 0 (None) | 000042  RETURN_VALUE | 
