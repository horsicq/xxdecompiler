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
# CPython 3.13, first line 1; 242 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (resource)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  LOAD_NAME 1 (unknown_action)
# 000012  PUSH_NULL
# 000014  CALL 0
# 000022  POP_TOP
# 000024  LOAD_NAME 2 (needs_release)
# 000026  TO_BOOL
# 000034  POP_JUMP_IF_FALSE 7 (to 52)
# 000038  LOAD_NAME 3 (release_resource)
# 000040  PUSH_NULL
# 000042  CALL 0
# 000050  POP_TOP
# 000052  LOAD_CONST 0 (None)
# 000054  LOAD_CONST 0 (None)
# 000056  LOAD_CONST 0 (None)
# 000058  CALL 2
# 000066  POP_TOP
# 000068  LOAD_CONST 1 (0)
# 000070  LOAD_CONST 0 (None)
# 000072  IMPORT_NAME 4 (imaginary_package)
# 000074  STORE_NAME 5 (backend)
# 000076  LOAD_NAME 6 (select_alternative)
# 000078  TO_BOOL
# 000086  POP_JUMP_IF_FALSE 4 (to 98)
# 000090  LOAD_CONST 1 (0)
# 000092  LOAD_CONST 0 (None)
# 000094  IMPORT_NAME 7 (alternative_package)
# 000096  STORE_NAME 8 (conditional_backend)
# 000098  NOP
# 000100  LOAD_CONST 1 (0)
# 000102  LOAD_CONST 0 (None)
# 000104  IMPORT_NAME 9 (optional_package)
# 000106  STORE_NAME 10 (protected_backend)
# 000108  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000110  MAKE_FUNCTION
# 000112  STORE_NAME 13 (imported)
# 000114  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000116  MAKE_FUNCTION
# 000118  STORE_NAME 14 (conditional)
# 000120  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000122  MAKE_FUNCTION
# 000124  STORE_NAME 15 (protected)
# 000126  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000128  MAKE_FUNCTION
# 000130  STORE_NAME 16 (documented)
# 000132  LOAD_CONST 6 (<marshal kind 19, count 0>)
# 000134  MAKE_FUNCTION
# 000136  STORE_NAME 17 (safe)
# 000138  RETURN_CONST 0 (None)
# 000140  PUSH_EXC_INFO
# 000142  LOAD_NAME 2 (needs_release)
# 000144  TO_BOOL
# 000152  POP_JUMP_IF_FALSE 8 (to 172)
# 000156  LOAD_NAME 3 (release_resource)
# 000158  PUSH_NULL
# 000160  CALL 0
# 000168  POP_TOP
# 000170  RERAISE 0
# 000172  RERAISE 0
# 000174  COPY 3
# 000176  POP_EXCEPT
# 000178  RERAISE 1
# 000180  PUSH_EXC_INFO
# 000182  WITH_EXCEPT_START
# 000184  TO_BOOL
# 000192  POP_JUMP_IF_TRUE 1 (to 198)
# 000196  RERAISE 2
# 000198  POP_TOP
# 000200  POP_EXCEPT
# 000202  POP_TOP
# 000204  POP_TOP
# 000206  JUMP_BACKWARD_NO_INTERRUPT 70 (to 68)
# 000208  COPY 3
# 000210  POP_EXCEPT
# 000212  RERAISE 1
# 000214  PUSH_EXC_INFO
# 000216  LOAD_NAME 11 (ImportError)
# 000218  CHECK_EXC_MATCH
# 000220  POP_JUMP_IF_FALSE 5 (to 234)
# 000224  POP_TOP
# 000226  LOAD_NAME 12 (replacement)
# 000228  STORE_NAME 10 (protected_backend)
# 000230  POP_EXCEPT
# 000232  JUMP_BACKWARD_NO_INTERRUPT 63 (to 108)
# 000234  RERAISE 0
# 000236  COPY 3
# 000238  POP_EXCEPT
# 000240  RERAISE 1
# exception table: 50 encoded bytes (validated)
# exception bytes +0: 83 01 41 1a 03 85 07 41 06 02 8c 0e 41 1a 03 b2
# exception bytes +16: 04 41 2b 00 c1 06 11 41 17 05 c1 17 03 41 1a 03
# exception bytes +32: c1 1a 0a 41 28 07 c1 2b 08 41 36 03 c1 35 01 41
# exception bytes +48: 36 03
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def imported(value):
    return (None or backend.transform)(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def conditional(value):
    return (None or conditional_backend.transform)(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected(value):
    return (None or protected_backend.transform)(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def documented(value):
    'A compiler docstring constant.'
    return ('A compiler docstring constant.' and backend.transform)(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
