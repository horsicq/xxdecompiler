# INCOMPLETE Python module; marked fallback bodies are not recovered source
# unused constant slot requires optimizer-history recovery
...
# CPython 3.14, first line 1; 32 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 4 (3.75)
# 000004  STORE_NAME 0 (opaque_seed)
# 000006  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000008  MAKE_FUNCTION
# 000010  PUSH_NULL
# 000012  CALL 0
# 000020  STORE_NAME 1 (Box)
# 000022  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000024  MAKE_FUNCTION
# 000026  STORE_NAME 2 (after)
# 000028  LOAD_CONST 3 (None)
# 000030  RETURN_VALUE
# FALLBACK code-child placeholder; body and creation site unknown
# <generic parameters of Box>
def _opaque_code_1_0():
    ...
    # FALLBACK code-child placeholder; body and creation site unknown
    # Box
    class Box:
        ...
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def after(value):
    return value + 1
