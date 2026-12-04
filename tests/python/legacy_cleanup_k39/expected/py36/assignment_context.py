# INCOMPLETE Python module; marked fallback bodies are not recovered source
def keep(value):
    if value:
        return 1
    else:
        return 2
def f(operation):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # legacy protected assignment context has no release-compatible unit spelling
    ...
    # CPython 3.6, first line 9; 32 code bytes
    # 000000  SETUP_FINALLY 16 (to 18) | 000002  LOAD_FAST 0 (operation) | 000004  CALL_FUNCTION 0 | 000006  DUP_TOP | 000008  STORE_FAST 1 (result) | 000010  LOAD_FAST 0 (operation) | 000012  STORE_ATTR 0 (attribute) | 000014  POP_BLOCK | 000016  LOAD_CONST 0 (None) | 000018  LOAD_FAST 0 (operation) | 000020  LOAD_ATTR 1 (close) | 000022  CALL_FUNCTION 0 | 000024  POP_TOP | 000026  END_FINALLY | 000028  LOAD_FAST 1 (result) | 000030  RETURN_VALUE | 
