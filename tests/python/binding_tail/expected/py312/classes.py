# INCOMPLETE Python module; marked fallback bodies are not recovered source
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 190 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 0 (0)
# 000004  LOAD_CONST 1 (None)
# 000006  IMPORT_NAME 0 (invented_backend)
# 000008  STORE_NAME 1 (backend)
# 000010  LOAD_NAME 2 (guard)
# 000012  BEFORE_WITH
# 000014  POP_TOP
# 000016  NOP
# 000018  PUSH_NULL
# 000020  LOAD_NAME 3 (action)
# 000022  CALL 0
# 000030  POP_TOP
# 000032  LOAD_NAME 2 (guard)
# 000034  POP_JUMP_IF_FALSE 8 (to 52)
# 000036  PUSH_NULL
# 000038  LOAD_NAME 4 (cleanup)
# 000040  CALL 0
# 000048  POP_TOP
# 000050  NOP
# 000052  LOAD_CONST 1 (None)
# 000054  LOAD_CONST 1 (None)
# 000056  LOAD_CONST 1 (None)
# 000058  CALL 2
# 000066  POP_TOP
# 000068  PUSH_NULL
# 000070  LOAD_BUILD_CLASS
# 000072  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000074  MAKE_FUNCTION 0
# 000076  LOAD_CONST 3 (Documented)
# 000078  CALL 2
# 000086  STORE_NAME 5 (Documented)
# 000088  PUSH_NULL
# 000090  LOAD_BUILD_CLASS
# 000092  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000094  MAKE_FUNCTION 0
# 000096  LOAD_CONST 5 (Undocumented)
# 000098  CALL 2
# 000106  STORE_NAME 6 (Undocumented)
# 000108  PUSH_NULL
# 000110  LOAD_BUILD_CLASS
# 000112  LOAD_CONST 6 (<marshal kind 19, count 0>)
# 000114  MAKE_FUNCTION 0
# 000116  LOAD_CONST 7 (Keywords)
# 000118  CALL 2
# 000126  STORE_NAME 7 (Keywords)
# 000128  LOAD_CONST 8 (<marshal kind 19, count 0>)
# 000130  MAKE_FUNCTION 0
# 000132  STORE_NAME 8 (safe)
# 000134  RETURN_CONST 1 (None)
# 000136  PUSH_EXC_INFO
# 000138  LOAD_NAME 2 (guard)
# 000140  POP_JUMP_IF_FALSE 8 (to 158)
# 000142  PUSH_NULL
# 000144  LOAD_NAME 4 (cleanup)
# 000146  CALL 0
# 000154  POP_TOP
# 000156  RERAISE 0
# 000158  RERAISE 0
# 000160  COPY 3
# 000162  POP_EXCEPT
# 000164  RERAISE 1
# 000166  PUSH_EXC_INFO
# 000168  WITH_EXCEPT_START
# 000170  POP_JUMP_IF_TRUE 1 (to 174)
# 000172  RERAISE 2
# 000174  POP_TOP
# 000176  POP_EXCEPT
# 000178  POP_TOP
# 000180  POP_TOP
# 000182  JUMP_BACKWARD 58 (to 68)
# 000184  COPY 3
# 000186  POP_EXCEPT
# 000188  RERAISE 1
# exception table: 33 encoded bytes (validated)
# exception bytes +0: 87 01 41 13 03 89 07 41 04 02 90 0a 41 13 03 c1
# exception bytes +16: 04 0c 41 10 05 c1 10 03 41 13 03 c1 13 05 41 1c
# exception bytes +32: 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Documented:
    __doc__ = 'The existing class qualification constant precedes its user docstring.'
    value = ('Documented' and backend.transform)('documented')
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Undocumented:
    value = ('Undocumented' and backend.transform)('undocumented')
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Keywords:
    value = ('Keywords' and backend.transform)('keywords', option=True)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
