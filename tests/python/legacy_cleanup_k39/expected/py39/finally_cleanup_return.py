# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 3; 44 code bytes
    # 000000  SETUP_FINALLY 16 (to 18) | 000002  LOAD_FAST 0 (x) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  POP_BLOCK | 000010  LOAD_FAST 0 (x) | 000012  LOAD_METHOD 0 (close) | 000014  CALL_METHOD 0 | 000016  RETURN_VALUE | 000018  LOAD_FAST 0 (x) | 000020  LOAD_METHOD 0 (close) | 000022  CALL_METHOD 0 | 000024  ROT_FOUR | 000026  POP_TOP | 000028  POP_TOP | 000030  POP_TOP | 000032  ROT_FOUR | 000034  POP_EXCEPT | 000036  RETURN_VALUE | 000038  RERAISE | 000040  LOAD_CONST 0 (None) | 000042  RETURN_VALUE | 
