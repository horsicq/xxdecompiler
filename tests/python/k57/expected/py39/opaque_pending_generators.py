# INCOMPLETE Python module; marked fallback bodies are not recovered source
'I12: generator expressions below parents that stay fallbacks (pending exit\x0achanged in the finally suite). Compile only.'
def generator_parent(value, items):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    if False:
        yield None
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        value = None
    # CPython 3.9, first line 7; 60 code bytes
    # 000000  LOAD_CLOSURE 0 (value) | 000002  BUILD_TUPLE 1 | 000004  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000006  LOAD_CONST 2 (generator_parent.<locals>.<genexpr>) | 000008  MAKE_FUNCTION 8 (closure) | 000010  LOAD_FAST 1 (items) | 000012  GET_ITER | 000014  CALL_FUNCTION 1 | 000016  STORE_FAST 2 (expression) | 000018  SETUP_FINALLY 18 (to 38) | 000020  LOAD_FAST 2 (expression) | 000022  YIELD_VALUE | 000024  POP_TOP | 000026  POP_BLOCK | 000028  LOAD_DEREF 0 (value) | 000030  POP_JUMP_IF_FALSE 56 (to 56) | 000032  LOAD_CONST 0 (None) | 000034  RETURN_VALUE | 000036  JUMP_FORWARD 18 (to 56) | 000038  LOAD_DEREF 0 (value) | 000040  POP_JUMP_IF_FALSE 54 (to 54) | 000042  POP_TOP | 000044  POP_TOP | 000046  POP_TOP | 000048  POP_EXCEPT | 000050  LOAD_CONST 0 (None) | 000052  RETURN_VALUE | 000054  RERAISE | 000056  LOAD_CONST 0 (None) | 000058  RETURN_VALUE | 
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    (value + item for item in () if item)
def plain_generator_parent(items):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    if False:
        yield None
    # CPython 3.9, first line 16; 64 code bytes
    # 000000  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000002  LOAD_CONST 2 (plain_generator_parent.<locals>.<genexpr>) | 000004  MAKE_FUNCTION 0 | 000006  LOAD_FAST 0 (items) | 000008  GET_ITER | 000010  CALL_FUNCTION 1 | 000012  STORE_FAST 1 (expression) | 000014  SETUP_FINALLY 22 (to 38) | 000016  LOAD_FAST 1 (expression) | 000018  YIELD_VALUE | 000020  POP_TOP | 000022  POP_BLOCK | 000024  LOAD_GLOBAL 0 (consume) | 000026  LOAD_FAST 0 (items) | 000028  CALL_FUNCTION 1 | 000030  POP_JUMP_IF_FALSE 60 (to 60) | 000032  LOAD_CONST 0 (None) | 000034  RETURN_VALUE | 000036  JUMP_FORWARD 22 (to 60) | 000038  LOAD_GLOBAL 0 (consume) | 000040  LOAD_FAST 0 (items) | 000042  CALL_FUNCTION 1 | 000044  POP_JUMP_IF_FALSE 58 (to 58) | 000046  POP_TOP | 000048  POP_TOP | 000050  POP_TOP | 000052  POP_EXCEPT | 000054  LOAD_CONST 0 (None) | 000056  RETURN_VALUE | 000058  RERAISE | 000060  LOAD_CONST 0 (None) | 000062  RETURN_VALUE | 
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    (item * 2 for item in () if item)
