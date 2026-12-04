# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(read, first):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 3; 28 code bytes
    # 000000  SETUP_FINALLY 14 (to 16) | 000002  LOAD_FAST 1 (first) | 000004  RAISE_VARARGS 1 | 000006  POP_BLOCK | 000008  LOAD_FAST 0 (read) | 000010  CALL_FUNCTION 0 | 000012  POP_TOP | 000014  JUMP_FORWARD 8 (to 24) | 000016  LOAD_FAST 0 (read) | 000018  CALL_FUNCTION 0 | 000020  POP_TOP | 000022  RERAISE | 000024  LOAD_CONST 0 (None) | 000026  RETURN_VALUE | 
