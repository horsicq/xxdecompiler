# INCOMPLETE Python module; marked fallback bodies are not recovered source
# opaque compiler bindings only; imports and values are not recovered source
if False:
    import _ as backend
if False:
    import _ as conditional_backend
if False:
    import _ as protected_backend
# source traversal would change name/local/constant table order
...
# CPython 3.11, first line 1; 230 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (resource)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  PUSH_NULL
# 000012  LOAD_NAME 1 (unknown_action)
# 000014  PRECALL 0
# 000018  CALL 0
# 000028  POP_TOP
# 000030  LOAD_NAME 2 (needs_release)
# 000032  POP_JUMP_FORWARD_IF_FALSE 10 (to 54)
# 000034  PUSH_NULL
# 000036  LOAD_NAME 3 (release_resource)
# 000038  PRECALL 0
# 000042  CALL 0
# 000052  POP_TOP
# 000054  JUMP_FORWARD 18 (to 92)
# 000056  PUSH_EXC_INFO
# 000058  LOAD_NAME 2 (needs_release)
# 000060  POP_JUMP_FORWARD_IF_FALSE 11 (to 84)
# 000062  PUSH_NULL
# 000064  LOAD_NAME 3 (release_resource)
# 000066  PRECALL 0
# 000070  CALL 0
# 000080  POP_TOP
# 000082  RERAISE 0
# 000084  RERAISE 0
# 000086  COPY 3
# 000088  POP_EXCEPT
# 000090  RERAISE 1
# 000092  LOAD_CONST 0 (None)
# 000094  LOAD_CONST 0 (None)
# 000096  LOAD_CONST 0 (None)
# 000098  PRECALL 2
# 000102  CALL 2
# 000112  POP_TOP
# 000114  JUMP_FORWARD 11 (to 138)
# 000116  PUSH_EXC_INFO
# 000118  WITH_EXCEPT_START
# 000120  POP_JUMP_FORWARD_IF_TRUE 4 (to 130)
# 000122  RERAISE 2
# 000124  COPY 3
# 000126  POP_EXCEPT
# 000128  RERAISE 1
# 000130  POP_TOP
# 000132  POP_EXCEPT
# 000134  POP_TOP
# 000136  POP_TOP
# 000138  LOAD_CONST 1 (0)
# 000140  LOAD_CONST 0 (None)
# 000142  IMPORT_NAME 4 (imaginary_package)
# 000144  STORE_NAME 5 (backend)
# 000146  LOAD_NAME 6 (select_alternative)
# 000148  POP_JUMP_FORWARD_IF_FALSE 4 (to 158)
# 000150  LOAD_CONST 1 (0)
# 000152  LOAD_CONST 0 (None)
# 000154  IMPORT_NAME 7 (alternative_package)
# 000156  STORE_NAME 8 (conditional_backend)
# 000158  NOP
# 000160  LOAD_CONST 1 (0)
# 000162  LOAD_CONST 0 (None)
# 000164  IMPORT_NAME 9 (optional_package)
# 000166  STORE_NAME 10 (protected_backend)
# 000168  JUMP_FORWARD 13 (to 196)
# 000170  PUSH_EXC_INFO
# 000172  LOAD_NAME 11 (ImportError)
# 000174  CHECK_EXC_MATCH
# 000176  POP_JUMP_FORWARD_IF_FALSE 5 (to 188)
# 000178  POP_TOP
# 000180  LOAD_NAME 12 (replacement)
# 000182  STORE_NAME 10 (protected_backend)
# 000184  POP_EXCEPT
# 000186  JUMP_FORWARD 4 (to 196)
# 000188  RERAISE 0
# 000190  COPY 3
# 000192  POP_EXCEPT
# 000194  RERAISE 1
# 000196  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000198  MAKE_FUNCTION 0
# 000200  STORE_NAME 13 (imported)
# 000202  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000204  MAKE_FUNCTION 0
# 000206  STORE_NAME 14 (conditional)
# 000208  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000210  MAKE_FUNCTION 0
# 000212  STORE_NAME 15 (protected)
# 000214  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000216  MAKE_FUNCTION 0
# 000218  STORE_NAME 16 (documented)
# 000220  LOAD_CONST 6 (<marshal kind 19, count 0>)
# 000222  MAKE_FUNCTION 0
# 000224  STORE_NAME 17 (safe)
# 000226  LOAD_CONST 0 (None)
# 000228  RETURN_VALUE
# exception table: 47 encoded bytes (validated)
# exception bytes +0: 83 01 3a 03 85 0a 1c 02 8f 0d 3a 03 9c 0f 2b 05
# exception bytes +16: ab 03 3a 03 ba 04 3e 07 c1 01 01 3e 07 c1 10 04
# exception bytes +32: 41 15 00 c1 15 07 41 1f 03 c1 1e 01 41 1f 03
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
