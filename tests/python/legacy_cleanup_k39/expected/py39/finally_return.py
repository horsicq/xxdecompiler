# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 3; 32 code bytes
    # 000000  SETUP_FINALLY 16 (to 18) | 000002  LOAD_FAST 0 (x) | 000004  CALL_FUNCTION 0 | 000006  POP_BLOCK | 000008  LOAD_FAST 0 (x) | 000010  LOAD_METHOD 0 (close) | 000012  CALL_METHOD 0 | 000014  POP_TOP | 000016  RETURN_VALUE | 000018  LOAD_FAST 0 (x) | 000020  LOAD_METHOD 0 (close) | 000022  CALL_METHOD 0 | 000024  POP_TOP | 000026  RERAISE | 000028  LOAD_CONST 0 (None) | 000030  RETURN_VALUE | 
