# INCOMPLETE Python module; marked fallback bodies are not recovered source
# opaque compiler bindings only; imports and values are not recovered source
if False:
    import _ as backend
if False:
    import _ as conditional_backend
if False:
    import _ as protected_backend
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 202 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (resource)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  PUSH_NULL
# 000012  LOAD_NAME 1 (unknown_action)
# 000014  CALL 0
# 000022  POP_TOP
# 000024  LOAD_NAME 2 (needs_release)
# 000026  POP_JUMP_IF_FALSE 8 (to 44)
# 000028  PUSH_NULL
# 000030  LOAD_NAME 3 (release_resource)
# 000032  CALL 0
# 000040  POP_TOP
# 000042  NOP
# 000044  LOAD_CONST 0 (None)
# 000046  LOAD_CONST 0 (None)
# 000048  LOAD_CONST 0 (None)
# 000050  CALL 2
# 000058  POP_TOP
# 000060  LOAD_CONST 1 (0)
# 000062  LOAD_CONST 0 (None)
# 000064  IMPORT_NAME 4 (imaginary_package)
# 000066  STORE_NAME 5 (backend)
# 000068  LOAD_NAME 6 (select_alternative)
# 000070  POP_JUMP_IF_FALSE 4 (to 80)
# 000072  LOAD_CONST 1 (0)
# 000074  LOAD_CONST 0 (None)
# 000076  IMPORT_NAME 7 (alternative_package)
# 000078  STORE_NAME 8 (conditional_backend)
# 000080  NOP
# 000082  LOAD_CONST 1 (0)
# 000084  LOAD_CONST 0 (None)
# 000086  IMPORT_NAME 9 (optional_package)
# 000088  STORE_NAME 10 (protected_backend)
# 000090  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000092  MAKE_FUNCTION 0
# 000094  STORE_NAME 13 (imported)
# 000096  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000098  MAKE_FUNCTION 0
# 000100  STORE_NAME 14 (conditional)
# 000102  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000104  MAKE_FUNCTION 0
# 000106  STORE_NAME 15 (protected)
# 000108  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000110  MAKE_FUNCTION 0
# 000112  STORE_NAME 16 (documented)
# 000114  LOAD_CONST 6 (<marshal kind 19, count 0>)
# 000116  MAKE_FUNCTION 0
# 000118  STORE_NAME 17 (safe)
# 000120  RETURN_CONST 0 (None)
# 000122  PUSH_EXC_INFO
# 000124  LOAD_NAME 2 (needs_release)
# 000126  POP_JUMP_IF_FALSE 8 (to 144)
# 000128  PUSH_NULL
# 000130  LOAD_NAME 3 (release_resource)
# 000132  CALL 0
# 000140  POP_TOP
# 000142  RERAISE 0
# 000144  RERAISE 0
# 000146  COPY 3
# 000148  POP_EXCEPT
# 000150  RERAISE 1
# 000152  PUSH_EXC_INFO
# 000154  WITH_EXCEPT_START
# 000156  POP_JUMP_IF_TRUE 1 (to 160)
# 000158  RERAISE 2
# 000160  POP_TOP
# 000162  POP_EXCEPT
# 000164  POP_TOP
# 000166  POP_TOP
# 000168  JUMP_BACKWARD 55 (to 60)
# 000170  COPY 3
# 000172  POP_EXCEPT
# 000174  RERAISE 1
# 000176  PUSH_EXC_INFO
# 000178  LOAD_NAME 11 (ImportError)
# 000180  CHECK_EXC_MATCH
# 000182  POP_JUMP_IF_FALSE 5 (to 194)
# 000184  POP_TOP
# 000186  LOAD_NAME 12 (replacement)
# 000188  STORE_NAME 10 (protected_backend)
# 000190  POP_EXCEPT
# 000192  JUMP_BACKWARD 52 (to 90)
# 000194  RERAISE 0
# 000196  COPY 3
# 000198  POP_EXCEPT
# 000200  RERAISE 1
# exception table: 48 encoded bytes (validated)
# exception bytes +0: 83 01 41 0c 03 85 07 3d 02 8c 0a 41 0c 03 a9 04
# exception bytes +16: 41 18 00 bd 0c 41 09 05 c1 09 03 41 0c 03 c1 0c
# exception bytes +32: 05 41 15 07 c1 18 07 41 22 03 c1 21 01 41 22 03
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
