# INCOMPLETE Python module; marked fallback bodies are not recovered source
# opaque compiler bindings only; imports and values are not recovered source
if False:
    import _ as backend
if False:
    import _ as optional
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 214 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 0 (0)
# 000004  LOAD_CONST 1 (None)
# 000006  IMPORT_NAME 0 (invented_primary)
# 000008  STORE_NAME 1 (backend)
# 000010  LOAD_CONST 0 (0)
# 000012  LOAD_CONST 2 (<marshal kind 14, count 1>)
# 000014  IMPORT_NAME 2 (invented_names)
# 000016  CALL_INTRINSIC_1 2 (INTRINSIC_IMPORT_STAR)
# 000018  POP_TOP
# 000020  LOAD_NAME 3 (alternate)
# 000022  STORE_NAME 1 (backend)
# 000024  DELETE_NAME 1 (backend)
# 000026  NOP
# 000028  LOAD_CONST 0 (0)
# 000030  LOAD_CONST 1 (None)
# 000032  IMPORT_NAME 4 (invented_optional)
# 000034  STORE_NAME 5 (optional)
# 000036  LOAD_NAME 7 (guard)
# 000038  BEFORE_WITH
# 000040  POP_TOP
# 000042  NOP
# 000044  PUSH_NULL
# 000046  LOAD_NAME 8 (action)
# 000048  CALL 0
# 000056  POP_TOP
# 000058  LOAD_NAME 7 (guard)
# 000060  POP_JUMP_IF_FALSE 8 (to 78)
# 000062  PUSH_NULL
# 000064  LOAD_NAME 9 (cleanup)
# 000066  CALL 0
# 000074  POP_TOP
# 000076  NOP
# 000078  LOAD_CONST 1 (None)
# 000080  LOAD_CONST 1 (None)
# 000082  LOAD_CONST 1 (None)
# 000084  CALL 2
# 000092  POP_TOP
# 000094  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000096  MAKE_FUNCTION 0
# 000098  STORE_NAME 10 (imported)
# 000100  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000102  MAKE_FUNCTION 0
# 000104  STORE_NAME 11 (protected)
# 000106  PUSH_NULL
# 000108  LOAD_BUILD_CLASS
# 000110  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000112  MAKE_FUNCTION 0
# 000114  LOAD_CONST 6 (Collision)
# 000116  CALL 2
# 000124  STORE_NAME 12 (Collision)
# 000126  LOAD_CONST 7 (<marshal kind 19, count 0>)
# 000128  MAKE_FUNCTION 0
# 000130  STORE_NAME 13 (safe)
# 000132  RETURN_CONST 1 (None)
# 000134  PUSH_EXC_INFO
# 000136  LOAD_NAME 6 (ImportError)
# 000138  CHECK_EXC_MATCH
# 000140  POP_JUMP_IF_FALSE 5 (to 152)
# 000142  POP_TOP
# 000144  LOAD_CONST 1 (None)
# 000146  STORE_NAME 5 (optional)
# 000148  POP_EXCEPT
# 000150  JUMP_BACKWARD 58 (to 36)
# 000152  RERAISE 0
# 000154  COPY 3
# 000156  POP_EXCEPT
# 000158  RERAISE 1
# 000160  PUSH_EXC_INFO
# 000162  LOAD_NAME 7 (guard)
# 000164  POP_JUMP_IF_FALSE 8 (to 182)
# 000166  PUSH_NULL
# 000168  LOAD_NAME 9 (cleanup)
# 000170  CALL 0
# 000178  POP_TOP
# 000180  RERAISE 0
# 000182  RERAISE 0
# 000184  COPY 3
# 000186  POP_EXCEPT
# 000188  RERAISE 1
# 000190  PUSH_EXC_INFO
# 000192  WITH_EXCEPT_START
# 000194  POP_JUMP_IF_TRUE 1 (to 198)
# 000196  RERAISE 2
# 000198  POP_TOP
# 000200  POP_EXCEPT
# 000202  POP_TOP
# 000204  POP_TOP
# 000206  JUMP_BACKWARD 57 (to 94)
# 000208  COPY 3
# 000210  POP_EXCEPT
# 000212  RERAISE 1
# exception table: 50 encoded bytes (validated)
# exception bytes +0: 8e 04 41 03 00 94 01 41 1f 03 96 07 41 10 02 9d
# exception bytes +16: 0a 41 1f 03 c1 03 07 41 0d 03 c1 0c 01 41 0d 03
# exception bytes +32: c1 10 0c 41 1c 05 c1 1c 03 41 1f 03 c1 1f 05 41
# exception bytes +48: 28 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def imported(value):
    return backend.transform(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected(value):
    return optional.transform(value, mode=True)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Collision:
    def backend(self):
        pass
    def global_receiver(self, value):
        return backend.transform(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
