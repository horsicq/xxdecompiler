# INCOMPLETE Python module; marked fallback bodies are not recovered source
def drive_parts(paths, separator, alternate):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy suspension across an exception-protected region lacks a resume/exit proof
    ...
    if False:
        yield None
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        alternate = None
    if False:
        separator = None
    # CPython 3.9, first line 3; 116 code bytes
    # 000000  LOAD_CLOSURE 0 (alternate) | 000002  LOAD_CLOSURE 1 (separator) | 000004  BUILD_TUPLE 2 | 000006  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000008  LOAD_CONST 2 (drive_parts.<locals>.<listcomp>) | 000010  MAKE_FUNCTION 8 (closure) | 000012  LOAD_FAST 0 (paths) | 000014  GET_ITER | 000016  CALL_FUNCTION 1 | 000018  STORE_FAST 3 (drives) | 000020  LOAD_CONST 3 (<marshal kind 19, count 0>) | 000022  LOAD_CONST 4 (drive_parts.<locals>.<setcomp>) | 000024  MAKE_FUNCTION 0 | 000026  LOAD_FAST 0 (paths) | 000028  GET_ITER | 000030  CALL_FUNCTION 1 | 000032  STORE_FAST 4 (pieces) | 000034  LOAD_CLOSURE 1 (separator) | 000036  BUILD_TUPLE 1 | 000038  LOAD_CONST 5 (<marshal kind 19, count 0>) | 000040  LOAD_CONST 6 (drive_parts.<locals>.<dictcomp>) | 000042  MAKE_FUNCTION 8 (closure) | 000044  LOAD_GLOBAL 0 (enumerate) | 000046  LOAD_FAST 0 (paths) | 000048  CALL_FUNCTION 1 | 000050  GET_ITER | 000052  CALL_FUNCTION 1 | 000054  STORE_FAST 5 (lookup) | 000056  LOAD_CLOSURE 1 (separator) | 000058  BUILD_TUPLE 1 | 000060  LOAD_CONST 7 (<marshal kind 19, count 0>) | 000062  LOAD_CONST 2 (drive_parts.<locals>.<listcomp>) | 000064  MAKE_FUNCTION 8 (closure) | 000066  LOAD_FAST 3 (drives) | 000068  GET_ITER | 000070  CALL_FUNCTION 1 | 000072  STORE_FAST 6 (nested) | 000074  SETUP_FINALLY 26 (to 102) | 000076  LOAD_FAST 3 (drives) | 000078  LOAD_FAST 4 (pieces) | 000080  LOAD_FAST 5 (lookup) | 000082  LOAD_FAST 6 (nested) | 000084  BUILD_TUPLE 4 | 000086  YIELD_VALUE | 000088  POP_TOP | 000090  POP_BLOCK | 000092  LOAD_DEREF 1 (separator) | 000094  LOAD_CONST 8 (1) | 000096  INPLACE_ADD | 000098  STORE_DEREF 1 (separator) | 000100  JUMP_FORWARD 10 (to 112) | 000102  LOAD_DEREF 1 (separator) | 000104  LOAD_CONST 8 (1) | 000106  INPLACE_ADD | 000108  STORE_DEREF 1 (separator) | 000110  RERAISE | 000112  LOAD_CONST 0 (None) | 000114  RETURN_VALUE | 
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
    # legacy suspension across an exception-protected region lacks a resume/exit proof
    ...
    if False:
        yield None
    # CPython 3.9, first line 14; 48 code bytes
    # 000000  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000002  LOAD_CONST 2 (keyword_parts.<locals>.<listcomp>) | 000004  MAKE_FUNCTION 0 | 000006  LOAD_FAST 0 (items) | 000008  GET_ITER | 000010  CALL_FUNCTION 1 | 000012  STORE_FAST 1 (joined) | 000014  SETUP_FINALLY 18 (to 34) | 000016  LOAD_FAST 1 (joined) | 000018  YIELD_VALUE | 000020  POP_TOP | 000022  POP_BLOCK | 000024  LOAD_GLOBAL 0 (consume) | 000026  LOAD_FAST 0 (items) | 000028  CALL_FUNCTION 1 | 000030  POP_TOP | 000032  JUMP_FORWARD 10 (to 44) | 000034  LOAD_GLOBAL 0 (consume) | 000036  LOAD_FAST 0 (items) | 000038  CALL_FUNCTION 1 | 000040  POP_TOP | 000042  RERAISE | 000044  LOAD_CONST 0 (None) | 000046  RETURN_VALUE | 
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    [item.format(width=4) for item in ()]
