# INCOMPLETE Python module; marked fallback bodies are not recovered source
'I12: generator expressions below parents that stay fallbacks (pending exit\x0achanged in the finally suite). Compile only.'
def generator_parent(value, items):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    if False:
        yield None
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        value = None
    # CPython 3.8, first line 7; 52 code bytes
    # 000000  LOAD_CLOSURE 0 (value) | 000002  BUILD_TUPLE 1 | 000004  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000006  LOAD_CONST 2 (generator_parent.<locals>.<genexpr>) | 000008  MAKE_FUNCTION 8 (closure) | 000010  LOAD_FAST 1 (items) | 000012  GET_ITER | 000014  CALL_FUNCTION 1 | 000016  STORE_FAST 2 (expression) | 000018  LOAD_CONST 0 (None) | 000020  SETUP_FINALLY 10 (to 32) | 000022  LOAD_FAST 2 (expression) | 000024  YIELD_VALUE | 000026  POP_TOP | 000028  POP_BLOCK | 000030  BEGIN_FINALLY | 000032  LOAD_DEREF 0 (value) | 000034  POP_JUMP_IF_FALSE 44 (to 44) | 000036  POP_FINALLY 0 | 000038  POP_TOP | 000040  LOAD_CONST 0 (None) | 000042  RETURN_VALUE | 000044  END_FINALLY | 000046  POP_TOP | 000048  LOAD_CONST 0 (None) | 000050  RETURN_VALUE | 
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    (value + item for item in () if item)
def plain_generator_parent(items):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    if False:
        yield None
    # CPython 3.8, first line 16; 52 code bytes
    # 000000  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000002  LOAD_CONST 2 (plain_generator_parent.<locals>.<genexpr>) | 000004  MAKE_FUNCTION 0 | 000006  LOAD_FAST 0 (items) | 000008  GET_ITER | 000010  CALL_FUNCTION 1 | 000012  STORE_FAST 1 (expression) | 000014  LOAD_CONST 0 (None) | 000016  SETUP_FINALLY 10 (to 28) | 000018  LOAD_FAST 1 (expression) | 000020  YIELD_VALUE | 000022  POP_TOP | 000024  POP_BLOCK | 000026  BEGIN_FINALLY | 000028  LOAD_GLOBAL 0 (consume) | 000030  LOAD_FAST 0 (items) | 000032  CALL_FUNCTION 1 | 000034  POP_JUMP_IF_FALSE 44 (to 44) | 000036  POP_FINALLY 0 | 000038  POP_TOP | 000040  LOAD_CONST 0 (None) | 000042  RETURN_VALUE | 000044  END_FINALLY | 000046  POP_TOP | 000048  LOAD_CONST 0 (None) | 000050  RETURN_VALUE | 
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    (item * 2 for item in () if item)
