# INCOMPLETE Python module; marked fallback bodies are not recovered source
# unused constant slot requires optimizer-history recovery
...
# CPython 3.14, first line 1; 28 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 5 (<marshal kind 7, count 5>)
# 000004  STORE_NAME 0 (RETAINED)
# 000006  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000008  MAKE_FUNCTION
# 000010  STORE_NAME 1 (direct)
# 000012  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000014  MAKE_FUNCTION
# 000016  STORE_NAME 2 (local)
# 000018  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000020  MAKE_FUNCTION
# 000022  STORE_NAME 3 (computed)
# 000024  LOAD_CONST 4 (None)
# 000026  RETURN_VALUE
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def direct(value):
    (None or namespace.work)(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def local(value):
    'A retained anchor.'
    ('A retained anchor.' and value.work)(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def computed(value):
    (None or factory(value).work)(value)
