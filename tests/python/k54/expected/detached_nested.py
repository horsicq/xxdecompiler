# INCOMPLETE Python module; marked fallback bodies are not recovered source
def outer(kind):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        kind = None
    # CPython 3.14, first line 3; 68 code bytes
    # 000000  MAKE_CELL 0 (kind)
    # 000002  RESUME 0
    # 000004  LOAD_CONST 6 (<marshal kind 7, count 5>)
    # 000006  STORE_FAST 1 (retained)
    # 000008  LOAD_FAST_BORROW 0 (kind)
    # 000010  BUILD_TUPLE 1
    # 000012  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000014  MAKE_FUNCTION
    # 000016  SET_FUNCTION_ATTRIBUTE 8 (closure)
    # 000018  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000020  MAKE_FUNCTION
    # 000022  SET_FUNCTION_ATTRIBUTE 16 (annotate)
    # 000024  STORE_FAST 2 (first)
    # 000026  LOAD_CONST 7 (<marshal kind 14, count 1>)
    # 000028  LOAD_FAST_BORROW 0 (kind)
    # 000030  BUILD_TUPLE 1
    # 000032  LOAD_CONST 3 (<marshal kind 19, count 0>)
    # 000034  MAKE_FUNCTION
    # 000036  SET_FUNCTION_ATTRIBUTE 8 (closure)
    # 000038  LOAD_FAST_BORROW 0 (kind)
    # 000040  BUILD_TUPLE 1
    # 000042  LOAD_CONST 4 (<marshal kind 19, count 0>)
    # 000044  MAKE_FUNCTION
    # 000046  SET_FUNCTION_ATTRIBUTE 8 (closure)
    # 000048  SET_FUNCTION_ATTRIBUTE 16 (annotate)
    # 000050  SET_FUNCTION_ATTRIBUTE 1 (defaults)
    # 000052  STORE_FAST 3 (second)
    # 000054  LOAD_CONST 5 (<marshal kind 19, count 0>)
    # 000056  MAKE_FUNCTION
    # 000058  STORE_FAST 4 (last)
    # 000060  LOAD_FAST_BORROW_LOAD_FAST_BORROW 35 (first, second)
    # 000062  LOAD_FAST_BORROW 4 (last)
    # 000064  BUILD_TUPLE 3
    # 000066  RETURN_VALUE
    # detached annotation signature recovered; defaults and decorators unknown
    def first(value: kind) -> kind:
        return value
    # detached annotation signature recovered; defaults and decorators unknown
    def second(value: kind) -> kind:
        return kind(value)
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def last(value):
        return value
