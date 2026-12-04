# INCOMPLETE Python module; marked fallback bodies are not recovered source
# opaque compiler bindings only; imports and values are not recovered source
if False:
    import _ as math
# source traversal would change name/local/constant table order
...
# CPython 3.14, first line 1; 30 code bytes
# 000000  RESUME 0
# 000002  LOAD_SMALL_INT 0
# 000004  LOAD_CONST 1 (None)
# 000006  IMPORT_NAME 0 (math)
# 000008  STORE_NAME 0 (math)
# 000010  LOAD_CONST 4 (3.75)
# 000012  STORE_NAME 1 (opaque_seed)
# 000014  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000016  MAKE_FUNCTION
# 000018  STORE_NAME 2 (angle)
# 000020  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000022  MAKE_FUNCTION
# 000024  STORE_NAME 3 (measure)
# 000026  LOAD_CONST 1 (None)
# 000028  RETURN_VALUE
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def angle(value):
    return math.sin(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def measure(value):
    return math.cos(value) + math.sin(value)
