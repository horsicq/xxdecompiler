# INCOMPLETE Python module; marked fallback bodies are not recovered source
def generator_parent(value, items):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy suspension across an exception-protected region lacks a resume/exit proof
    ...
    if False:
        yield None
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        value = None
    # CPython 3.9, first line 3; 52 code bytes
    # 000000  LOAD_CLOSURE 0 (value) | 000002  BUILD_TUPLE 1 | 000004  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000006  LOAD_CONST 2 (generator_parent.<locals>.<genexpr>) | 000008  MAKE_FUNCTION 8 (closure) | 000010  LOAD_FAST 1 (items) | 000012  GET_ITER | 000014  CALL_FUNCTION 1 | 000016  STORE_FAST 2 (expression) | 000018  SETUP_FINALLY 18 (to 38) | 000020  LOAD_FAST 2 (expression) | 000022  YIELD_VALUE | 000024  POP_TOP | 000026  POP_BLOCK | 000028  LOAD_DEREF 0 (value) | 000030  LOAD_CONST 3 (1) | 000032  INPLACE_ADD | 000034  STORE_DEREF 0 (value) | 000036  JUMP_FORWARD 10 (to 48) | 000038  LOAD_DEREF 0 (value) | 000040  LOAD_CONST 3 (1) | 000042  INPLACE_ADD | 000044  STORE_DEREF 0 (value) | 000046  RERAISE | 000048  LOAD_CONST 0 (None) | 000050  RETURN_VALUE | 
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    (value + item for item in () if item)
def plain_generator_parent(items):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # legacy suspension across an exception-protected region lacks a resume/exit proof
    ...
    if False:
        yield None
    # CPython 3.9, first line 11; 48 code bytes
    # 000000  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000002  LOAD_CONST 2 (plain_generator_parent.<locals>.<genexpr>) | 000004  MAKE_FUNCTION 0 | 000006  LOAD_FAST 0 (items) | 000008  GET_ITER | 000010  CALL_FUNCTION 1 | 000012  STORE_FAST 1 (expression) | 000014  SETUP_FINALLY 18 (to 34) | 000016  LOAD_FAST 1 (expression) | 000018  YIELD_VALUE | 000020  POP_TOP | 000022  POP_BLOCK | 000024  LOAD_GLOBAL 0 (consume) | 000026  LOAD_FAST 0 (items) | 000028  CALL_FUNCTION 1 | 000030  POP_TOP | 000032  JUMP_FORWARD 10 (to 44) | 000034  LOAD_GLOBAL 0 (consume) | 000036  LOAD_FAST 0 (items) | 000038  CALL_FUNCTION 1 | 000040  POP_TOP | 000042  RERAISE | 000044  LOAD_CONST 0 (None) | 000046  RETURN_VALUE | 
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    (item * 2 for item in () if item)
