# INCOMPLETE Python module; marked fallback bodies are not recovered source
'I12: comprehensions below parents that stay fallbacks (pending exit changed\x0ain the finally suite). Compile only.'
def drive_parts(paths, separator, alternate):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    if False:
        yield None
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        alternate = None
    if False:
        separator = None
    # CPython 3.9, first line 7; 124 code bytes
    # 000000  LOAD_CLOSURE 0 (alternate) | 000002  LOAD_CLOSURE 1 (separator) | 000004  BUILD_TUPLE 2 | 000006  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000008  LOAD_CONST 2 (drive_parts.<locals>.<listcomp>) | 000010  MAKE_FUNCTION 8 (closure) | 000012  LOAD_FAST 0 (paths) | 000014  GET_ITER | 000016  CALL_FUNCTION 1 | 000018  STORE_FAST 3 (drives) | 000020  LOAD_CONST 3 (<marshal kind 19, count 0>) | 000022  LOAD_CONST 4 (drive_parts.<locals>.<setcomp>) | 000024  MAKE_FUNCTION 0 | 000026  LOAD_FAST 0 (paths) | 000028  GET_ITER | 000030  CALL_FUNCTION 1 | 000032  STORE_FAST 4 (pieces) | 000034  LOAD_CLOSURE 1 (separator) | 000036  BUILD_TUPLE 1 | 000038  LOAD_CONST 5 (<marshal kind 19, count 0>) | 000040  LOAD_CONST 6 (drive_parts.<locals>.<dictcomp>) | 000042  MAKE_FUNCTION 8 (closure) | 000044  LOAD_GLOBAL 0 (enumerate) | 000046  LOAD_FAST 0 (paths) | 000048  CALL_FUNCTION 1 | 000050  GET_ITER | 000052  CALL_FUNCTION 1 | 000054  STORE_FAST 5 (lookup) | 000056  LOAD_CLOSURE 1 (separator) | 000058  BUILD_TUPLE 1 | 000060  LOAD_CONST 7 (<marshal kind 19, count 0>) | 000062  LOAD_CONST 2 (drive_parts.<locals>.<listcomp>) | 000064  MAKE_FUNCTION 8 (closure) | 000066  LOAD_FAST 3 (drives) | 000068  GET_ITER | 000070  CALL_FUNCTION 1 | 000072  STORE_FAST 6 (nested) | 000074  SETUP_FINALLY 26 (to 102) | 000076  LOAD_FAST 3 (drives) | 000078  LOAD_FAST 4 (pieces) | 000080  LOAD_FAST 5 (lookup) | 000082  LOAD_FAST 6 (nested) | 000084  BUILD_TUPLE 4 | 000086  YIELD_VALUE | 000088  POP_TOP | 000090  POP_BLOCK | 000092  LOAD_DEREF 1 (separator) | 000094  POP_JUMP_IF_FALSE 120 (to 120) | 000096  LOAD_CONST 0 (None) | 000098  RETURN_VALUE | 000100  JUMP_FORWARD 18 (to 120) | 000102  LOAD_DEREF 1 (separator) | 000104  POP_JUMP_IF_FALSE 118 (to 118) | 000106  POP_TOP | 000108  POP_TOP | 000110  POP_TOP | 000112  POP_EXCEPT | 000114  LOAD_CONST 0 (None) | 000116  RETURN_VALUE | 000118  RERAISE | 000120  LOAD_CONST 0 (None) | 000122  RETURN_VALUE | 
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    [split(path.replace(alternate, separator).lower()) for path in ()]
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    {piece for piece in () if piece}
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    {name: index for (index, name) in () if name != separator}
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    [[part for part in group if part if part != separator] for group in ()]
def keyword_parts(items):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    if False:
        yield None
    # CPython 3.9, first line 19; 64 code bytes
    # 000000  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000002  LOAD_CONST 2 (keyword_parts.<locals>.<listcomp>) | 000004  MAKE_FUNCTION 0 | 000006  LOAD_FAST 0 (items) | 000008  GET_ITER | 000010  CALL_FUNCTION 1 | 000012  STORE_FAST 1 (joined) | 000014  SETUP_FINALLY 22 (to 38) | 000016  LOAD_FAST 1 (joined) | 000018  YIELD_VALUE | 000020  POP_TOP | 000022  POP_BLOCK | 000024  LOAD_GLOBAL 0 (consume) | 000026  LOAD_FAST 0 (items) | 000028  CALL_FUNCTION 1 | 000030  POP_JUMP_IF_FALSE 60 (to 60) | 000032  LOAD_CONST 0 (None) | 000034  RETURN_VALUE | 000036  JUMP_FORWARD 22 (to 60) | 000038  LOAD_GLOBAL 0 (consume) | 000040  LOAD_FAST 0 (items) | 000042  CALL_FUNCTION 1 | 000044  POP_JUMP_IF_FALSE 58 (to 58) | 000046  POP_TOP | 000048  POP_TOP | 000050  POP_TOP | 000052  POP_EXCEPT | 000054  LOAD_CONST 0 (None) | 000056  RETURN_VALUE | 000058  RERAISE | 000060  LOAD_CONST 0 (None) | 000062  RETURN_VALUE | 
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    [item.format(width=4) for item in ()]
