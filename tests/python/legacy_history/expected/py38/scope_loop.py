# INCOMPLETE Python module; marked fallback bodies are not recovered source
def guarded(flag, condition, step, done):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy multi-test dead edge requires a source-suite placement proof
    ...
    # CPython 3.8, first line 3; 30 code bytes
    # 000000  LOAD_FAST 0 (flag) | 000002  POP_JUMP_IF_FALSE 20 (to 20) | 000004  LOAD_FAST 1 (condition) | 000006  CALL_FUNCTION 0 | 000008  POP_JUMP_IF_FALSE 26 (to 26) | 000010  LOAD_FAST 2 (step) | 000012  CALL_FUNCTION 0 | 000014  POP_TOP | 000016  JUMP_ABSOLUTE 4 (to 4) | 000018  JUMP_FORWARD 6 (to 26) | 000020  LOAD_FAST 3 (done) | 000022  CALL_FUNCTION 0 | 000024  POP_TOP | 000026  LOAD_CONST 0 (None) | 000028  RETURN_VALUE | 
