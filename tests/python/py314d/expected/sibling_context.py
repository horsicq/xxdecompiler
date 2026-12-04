# INCOMPLETE Python module; marked fallback bodies are not recovered source
# unused constant slot requires optimizer-history recovery
...
# CPython 3.14, first line 1; 42 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 4 (3.75)
# 000004  STORE_NAME 0 (opaque_seed)
# 000006  LOAD_NAME 1 (enabled)
# 000008  TO_BOOL
# 000016  POP_JUMP_IF_FALSE 6 (to 32)
# 000020  NOT_TAKEN
# 000022  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000024  MAKE_FUNCTION
# 000026  STORE_NAME 2 (sibling)
# 000028  LOAD_CONST 3 (None)
# 000030  RETURN_VALUE
# 000032  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000034  MAKE_FUNCTION
# 000036  STORE_NAME 2 (sibling)
# 000038  LOAD_CONST 3 (None)
# 000040  RETURN_VALUE
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def sibling(value):
    return value + 1
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def sibling(value):
    return value * 2
