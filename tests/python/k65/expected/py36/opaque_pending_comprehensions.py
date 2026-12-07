# INCOMPLETE Python module; marked fallback bodies are not recovered source
'I12: comprehensions below parents that stay fallbacks (pending exit changed\x0ain the finally suite). Compile only.'
def drive_parts(paths, separator, alternate):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    if False:
        yield None
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        alternate = None
    if False:
        separator = None
    # CPython 3.6, first line 7; 108 code bytes
    # 000000  LOAD_CLOSURE 0 (alternate) | 000002  LOAD_CLOSURE 1 (separator) | 000004  BUILD_TUPLE 2 | 000006  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000008  LOAD_CONST 2 (drive_parts.<locals>.<listcomp>) | 000010  MAKE_FUNCTION 8 | 000012  LOAD_FAST 0 (paths) | 000014  GET_ITER | 000016  CALL_FUNCTION 1 | 000018  STORE_FAST 3 (drives) | 000020  LOAD_CONST 3 (<marshal kind 19, count 0>) | 000022  LOAD_CONST 4 (drive_parts.<locals>.<setcomp>) | 000024  MAKE_FUNCTION 0 | 000026  LOAD_FAST 0 (paths) | 000028  GET_ITER | 000030  CALL_FUNCTION 1 | 000032  STORE_FAST 4 (pieces) | 000034  LOAD_CLOSURE 1 (separator) | 000036  BUILD_TUPLE 1 | 000038  LOAD_CONST 5 (<marshal kind 19, count 0>) | 000040  LOAD_CONST 6 (drive_parts.<locals>.<dictcomp>) | 000042  MAKE_FUNCTION 8 | 000044  LOAD_GLOBAL 0 (enumerate) | 000046  LOAD_FAST 0 (paths) | 000048  CALL_FUNCTION 1 | 000050  GET_ITER | 000052  CALL_FUNCTION 1 | 000054  STORE_FAST 5 (lookup) | 000056  LOAD_CLOSURE 1 (separator) | 000058  BUILD_TUPLE 1 | 000060  LOAD_CONST 7 (<marshal kind 19, count 0>) | 000062  LOAD_CONST 2 (drive_parts.<locals>.<listcomp>) | 000064  MAKE_FUNCTION 8 | 000066  LOAD_FAST 3 (drives) | 000068  GET_ITER | 000070  CALL_FUNCTION 1 | 000072  STORE_FAST 6 (nested) | 000074  SETUP_FINALLY 18 (to 94) | 000076  LOAD_FAST 3 (drives) | 000078  LOAD_FAST 4 (pieces) | 000080  LOAD_FAST 5 (lookup) | 000082  LOAD_FAST 6 (nested) | 000084  BUILD_TUPLE 4 | 000086  YIELD_VALUE | 000088  POP_TOP | 000090  POP_BLOCK | 000092  LOAD_CONST 0 (None) | 000094  LOAD_DEREF 1 (separator) | 000096  POP_JUMP_IF_FALSE 102 (to 102) | 000098  LOAD_CONST 0 (None) | 000100  RETURN_VALUE | 000102  END_FINALLY | 000104  LOAD_CONST 0 (None) | 000106  RETURN_VALUE | 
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
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    if False:
        yield None
    # CPython 3.6, first line 19; 44 code bytes
    # 000000  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000002  LOAD_CONST 2 (keyword_parts.<locals>.<listcomp>) | 000004  MAKE_FUNCTION 0 | 000006  LOAD_FAST 0 (items) | 000008  GET_ITER | 000010  CALL_FUNCTION 1 | 000012  STORE_FAST 1 (joined) | 000014  SETUP_FINALLY 10 (to 26) | 000016  LOAD_FAST 1 (joined) | 000018  YIELD_VALUE | 000020  POP_TOP | 000022  POP_BLOCK | 000024  LOAD_CONST 0 (None) | 000026  LOAD_GLOBAL 0 (consume) | 000028  LOAD_FAST 0 (items) | 000030  CALL_FUNCTION 1 | 000032  POP_JUMP_IF_FALSE 38 (to 38) | 000034  LOAD_CONST 0 (None) | 000036  RETURN_VALUE | 000038  END_FINALLY | 000040  LOAD_CONST 0 (None) | 000042  RETURN_VALUE | 
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    [item.format(width=4) for item in ()]
