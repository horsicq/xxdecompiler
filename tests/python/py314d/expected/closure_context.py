# INCOMPLETE Python module; marked fallback bodies are not recovered source
def outer(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        value = None
    # CPython 3.14, first line 3; 24 code bytes
    # 000000  MAKE_CELL 0 (value)
    # 000002  RESUME 0
    # 000004  LOAD_CONST 2 (3.75)
    # 000006  STORE_FAST 1 (opaque_seed)
    # 000008  LOAD_FAST_BORROW 0 (value)
    # 000010  BUILD_TUPLE 1
    # 000012  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000014  MAKE_FUNCTION
    # 000016  SET_FUNCTION_ATTRIBUTE 8 (closure)
    # 000018  STORE_FAST 2 (child)
    # 000020  LOAD_FAST_BORROW 2 (child)
    # 000022  RETURN_VALUE
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def child(other):
        return value + other
