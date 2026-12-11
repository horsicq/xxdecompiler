# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K89: statements behind a raise in the same suite (3.6-3.8 keep them).'
def check(value, strict):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 6; 24 code bytes
    # 000000  LOAD_FAST 0 (value) | 000002  POP_JUMP_IF_FALSE 20 (to 20) | 000004  LOAD_FAST 1 (strict) | 000006  POP_JUMP_IF_TRUE 20 (to 20) | 000008  LOAD_GLOBAL 0 (ValueError) | 000010  LOAD_CONST 1 (value) | 000012  CALL_FUNCTION 1 | 000014  RAISE_VARARGS 1 | 000016  LOAD_CONST 2 (0) | 000018  STORE_FAST 0 (value) | 000020  LOAD_FAST 0 (value) | 000022  RETURN_VALUE | 
def stop(log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 14; 22 code bytes
    # 000000  LOAD_GLOBAL 0 (RuntimeError) | 000002  LOAD_FAST 0 (log) | 000004  CALL_FUNCTION 1 | 000006  RAISE_VARARGS 1 | 000008  LOAD_FAST 0 (log) | 000010  LOAD_METHOD 1 (append) | 000012  LOAD_CONST 1 (1) | 000014  CALL_METHOD 1 | 000016  POP_TOP | 000018  LOAD_CONST 0 (None) | 000020  RETURN_VALUE | 
