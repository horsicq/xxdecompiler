# INCOMPLETE Python module; marked fallback bodies are not recovered source
def owner(items):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.14, first line 3; 42 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_CONST 2 (3.75)
    # 000004  STORE_FAST 1 (opaque_seed)
    # 000006  LOAD_GLOBAL 1 (sum + NULL)
    # 000016  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000018  MAKE_FUNCTION
    # 000020  LOAD_FAST_BORROW 0 (items)
    # 000022  GET_ITER
    # 000024  CALL 0
    # 000032  CALL 1
    # 000040  RETURN_VALUE
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    (value + 1 for value in ())
