# INCOMPLETE Python module; marked fallback bodies are not recovered source
def annotated(value: int) -> str:
    # FALLBACK code object 2; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.14, first line 3; 28 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_CONST 1 (3.75)
    # 000004  STORE_FAST 1 (opaque_seed)
    # 000006  LOAD_GLOBAL 1 (str + NULL)
    # 000016  LOAD_FAST_BORROW 0 (value)
    # 000018  CALL 1
    # 000026  RETURN_VALUE
