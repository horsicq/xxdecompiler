# INCOMPLETE Python module; marked fallback bodies are not recovered source
def outer():
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.14, first line 3; 28 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_CONST 4 (3.75)
    # 000004  STORE_FAST 0 (opaque_seed)
    # 000006  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000008  MAKE_FUNCTION
    # 000010  STORE_FAST 1 (uses_global)
    # 000012  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000014  MAKE_FUNCTION
    # 000016  LOAD_CONST 3 (<marshal kind 19, count 0>)
    # 000018  MAKE_FUNCTION
    # 000020  SET_FUNCTION_ATTRIBUTE 16 (annotate)
    # 000022  STORE_FAST 2 (later)
    # 000024  LOAD_FAST_BORROW 2 (later)
    # 000026  RETURN_VALUE
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def uses_global():
        return __annotate__
    # detached annotation signature recovered; defaults and decorators unknown
    def later(value: int):
        return value
