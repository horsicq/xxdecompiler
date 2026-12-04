# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 3; 30 code bytes
    # 000000  SETUP_FINALLY 14 (to 16) | 000002  POP_BLOCK | 000004  LOAD_FAST 0 (x) | 000006  LOAD_METHOD 0 (close) | 000008  CALL_METHOD 0 | 000010  POP_TOP | 000012  LOAD_CONST 1 (7) | 000014  RETURN_VALUE | 000016  LOAD_FAST 0 (x) | 000018  LOAD_METHOD 0 (close) | 000020  CALL_METHOD 0 | 000022  POP_TOP | 000024  RERAISE | 000026  LOAD_CONST 0 (None) | 000028  RETURN_VALUE | 
