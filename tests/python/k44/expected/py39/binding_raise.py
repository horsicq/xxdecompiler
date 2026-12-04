# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(read, first, second):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 3; 56 code bytes
    # 000000  SETUP_FINALLY 10 (to 12) | 000002  LOAD_FAST 0 (read) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  POP_BLOCK | 000010  JUMP_FORWARD 40 (to 52) | 000012  DUP_TOP | 000014  LOAD_FAST 1 (first) | 000016  JUMP_IF_NOT_EXC_MATCH 50 (to 50) | 000018  POP_TOP | 000020  STORE_FAST 3 (error) | 000022  POP_TOP | 000024  SETUP_FINALLY 16 (to 42) | 000026  LOAD_FAST 2 (second) | 000028  RAISE_VARARGS 1 | 000030  POP_BLOCK | 000032  POP_EXCEPT | 000034  LOAD_CONST 0 (None) | 000036  STORE_FAST 3 (error) | 000038  DELETE_FAST 3 (error) | 000040  JUMP_FORWARD 10 (to 52) | 000042  LOAD_CONST 0 (None) | 000044  STORE_FAST 3 (error) | 000046  DELETE_FAST 3 (error) | 000048  RERAISE | 000050  RERAISE | 000052  LOAD_CONST 0 (None) | 000054  RETURN_VALUE | 
