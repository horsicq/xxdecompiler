# INCOMPLETE Python module; marked fallback bodies are not recovered source
# opaque compiler bindings only; imports and values are not recovered source
if False:
    import _ as backend
# source traversal would change name/local/constant table order
...
# CPython 3.11, first line 1; 166 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 0 (0)
# 000004  LOAD_CONST 1 (<marshal kind 14, count 1>)
# 000006  IMPORT_NAME 0 (invented_package)
# 000008  IMPORT_FROM 1 (implementation)
# 000010  STORE_NAME 2 (backend)
# 000012  POP_TOP
# 000014  LOAD_NAME 3 (guard)
# 000016  BEFORE_WITH
# 000018  POP_TOP
# 000020  NOP
# 000022  PUSH_NULL
# 000024  LOAD_NAME 4 (action)
# 000026  PRECALL 0
# 000030  CALL 0
# 000040  POP_TOP
# 000042  LOAD_NAME 3 (guard)
# 000044  POP_JUMP_FORWARD_IF_FALSE 10 (to 66)
# 000046  PUSH_NULL
# 000048  LOAD_NAME 5 (cleanup)
# 000050  PRECALL 0
# 000054  CALL 0
# 000064  POP_TOP
# 000066  JUMP_FORWARD 18 (to 104)
# 000068  PUSH_EXC_INFO
# 000070  LOAD_NAME 3 (guard)
# 000072  POP_JUMP_FORWARD_IF_FALSE 11 (to 96)
# 000074  PUSH_NULL
# 000076  LOAD_NAME 5 (cleanup)
# 000078  PRECALL 0
# 000082  CALL 0
# 000092  POP_TOP
# 000094  RERAISE 0
# 000096  RERAISE 0
# 000098  COPY 3
# 000100  POP_EXCEPT
# 000102  RERAISE 1
# 000104  LOAD_CONST 2 (None)
# 000106  LOAD_CONST 2 (None)
# 000108  LOAD_CONST 2 (None)
# 000110  PRECALL 2
# 000114  CALL 2
# 000124  POP_TOP
# 000126  JUMP_FORWARD 11 (to 150)
# 000128  PUSH_EXC_INFO
# 000130  WITH_EXCEPT_START
# 000132  POP_JUMP_FORWARD_IF_TRUE 4 (to 142)
# 000134  RERAISE 2
# 000136  COPY 3
# 000138  POP_EXCEPT
# 000140  RERAISE 1
# 000142  POP_TOP
# 000144  POP_EXCEPT
# 000146  POP_TOP
# 000148  POP_TOP
# 000150  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000152  MAKE_FUNCTION 0
# 000154  STORE_NAME 6 (imported)
# 000156  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000158  MAKE_FUNCTION 0
# 000160  STORE_NAME 7 (safe)
# 000162  LOAD_CONST 2 (None)
# 000164  RETURN_VALUE
# exception table: 35 encoded bytes (validated)
# exception bytes +0: 89 01 41 00 03 8b 0a 22 02 95 0d 41 00 03 a2 0f
# exception bytes +16: 31 05 b1 03 41 00 03 c1 00 04 41 04 07 c1 07 01
# exception bytes +32: 41 04 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def imported(value):
    return backend.transform(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
