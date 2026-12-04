# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.10, first line 1; 172 code bytes
# 000000  LOAD_NAME 0 (resource)
# 000002  SETUP_WITH 26 (to 56)
# 000004  POP_TOP
# 000006  SETUP_FINALLY 10 (to 28)
# 000008  LOAD_NAME 1 (unknown_action)
# 000010  CALL_FUNCTION 0
# 000012  POP_TOP
# 000014  POP_BLOCK
# 000016  LOAD_NAME 2 (needs_release)
# 000018  POP_JUMP_IF_FALSE 13 (to 26)
# 000020  LOAD_NAME 3 (release_resource)
# 000022  CALL_FUNCTION 0
# 000024  POP_TOP
# 000026  JUMP_FORWARD 7 (to 42)
# 000028  LOAD_NAME 2 (needs_release)
# 000030  POP_JUMP_IF_FALSE 20 (to 40)
# 000032  LOAD_NAME 3 (release_resource)
# 000034  CALL_FUNCTION 0
# 000036  POP_TOP
# 000038  RERAISE 0
# 000040  RERAISE 0
# 000042  POP_BLOCK
# 000044  LOAD_CONST 0 (None)
# 000046  DUP_TOP
# 000048  DUP_TOP
# 000050  CALL_FUNCTION 3
# 000052  POP_TOP
# 000054  JUMP_FORWARD 8 (to 72)
# 000056  WITH_EXCEPT_START
# 000058  POP_JUMP_IF_TRUE 31 (to 62)
# 000060  RERAISE 1
# 000062  POP_TOP
# 000064  POP_TOP
# 000066  POP_TOP
# 000068  POP_EXCEPT
# 000070  POP_TOP
# 000072  LOAD_CONST 1 (0)
# 000074  LOAD_CONST 0 (None)
# 000076  IMPORT_NAME 4 (imaginary_package)
# 000078  STORE_NAME 5 (backend)
# 000080  LOAD_NAME 6 (select_alternative)
# 000082  POP_JUMP_IF_FALSE 46 (to 92)
# 000084  LOAD_CONST 1 (0)
# 000086  LOAD_CONST 0 (None)
# 000088  IMPORT_NAME 7 (alternative_package)
# 000090  STORE_NAME 8 (conditional_backend)
# 000092  SETUP_FINALLY 6 (to 106)
# 000094  LOAD_CONST 1 (0)
# 000096  LOAD_CONST 0 (None)
# 000098  IMPORT_NAME 9 (optional_package)
# 000100  STORE_NAME 10 (protected_backend)
# 000102  POP_BLOCK
# 000104  JUMP_FORWARD 11 (to 128)
# 000106  DUP_TOP
# 000108  LOAD_NAME 11 (ImportError)
# 000110  JUMP_IF_NOT_EXC_MATCH 63 (to 126)
# 000112  POP_TOP
# 000114  POP_TOP
# 000116  POP_TOP
# 000118  LOAD_NAME 12 (replacement)
# 000120  STORE_NAME 10 (protected_backend)
# 000122  POP_EXCEPT
# 000124  JUMP_FORWARD 1 (to 128)
# 000126  RERAISE 0
# 000128  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000130  LOAD_CONST 3 (imported)
# 000132  MAKE_FUNCTION 0
# 000134  STORE_NAME 13 (imported)
# 000136  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000138  LOAD_CONST 5 (conditional)
# 000140  MAKE_FUNCTION 0
# 000142  STORE_NAME 14 (conditional)
# 000144  LOAD_CONST 6 (<marshal kind 19, count 0>)
# 000146  LOAD_CONST 7 (protected)
# 000148  MAKE_FUNCTION 0
# 000150  STORE_NAME 15 (protected)
# 000152  LOAD_CONST 8 (<marshal kind 19, count 0>)
# 000154  LOAD_CONST 9 (documented)
# 000156  MAKE_FUNCTION 0
# 000158  STORE_NAME 16 (documented)
# 000160  LOAD_CONST 10 (<marshal kind 19, count 0>)
# 000162  LOAD_CONST 11 (safe)
# 000164  MAKE_FUNCTION 0
# 000166  STORE_NAME 17 (safe)
# 000168  LOAD_CONST 0 (None)
# 000170  RETURN_VALUE
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def imported(value):
    return backend.transform(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def conditional(value):
    return conditional_backend.transform(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected(value):
    return protected_backend.transform(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def documented(value):
    'A compiler docstring constant.'
    return backend.transform(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
