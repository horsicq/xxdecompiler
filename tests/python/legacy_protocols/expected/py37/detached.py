# INCOMPLETE Python module; marked fallback bodies are not recovered source
# legacy exception block stack requires P6/P8 handler and pending-exit recovery
...
# CPython 3.7, first line 3; 70 code bytes
# 000000  SETUP_FINALLY 10 (to 12) | 000002  LOAD_NAME 0 (unavailable) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  POP_BLOCK | 000010  LOAD_CONST 0 (None) | 000012  LOAD_NAME 1 (release) | 000014  CALL_FUNCTION 0 | 000016  POP_TOP | 000018  END_FINALLY | 000020  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000022  LOAD_CONST 2 (repeated) | 000024  MAKE_FUNCTION 0 | 000026  STORE_NAME 2 (repeated) | 000028  LOAD_CONST 3 (<marshal kind 19, count 0>) | 000030  LOAD_CONST 2 (repeated) | 000032  MAKE_FUNCTION 0 | 000034  STORE_NAME 2 (repeated) | 000036  LOAD_CONST 4 (<marshal kind 19, count 0>) | 000038  LOAD_CONST 5 (<lambda>) | 000040  MAKE_FUNCTION 0 | 000042  STORE_NAME 3 (anonymous) | 000044  LOAD_CONST 6 (<marshal kind 19, count 0>) | 000046  LOAD_CONST 7 (<listcomp>) | 000048  MAKE_FUNCTION 0 | 000050  LOAD_NAME 4 (values) | 000052  GET_ITER | 000054  CALL_FUNCTION 1 | 000056  STORE_NAME 5 (items) | 000058  LOAD_CONST 8 (<marshal kind 19, count 0>) | 000060  LOAD_CONST 9 (following) | 000062  MAKE_FUNCTION 0 | 000064  STORE_NAME 6 (following) | 000066  LOAD_CONST 0 (None) | 000068  RETURN_VALUE | 
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def repeated():
    return 17
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def repeated():
    return 23
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
(lambda value: value + 1)
(
    # FALLBACK code-child placeholder; body and creation site unknown
    # <listcomp>
    [None for _code_4 in ()]
)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def following(value):
    return value * 3
