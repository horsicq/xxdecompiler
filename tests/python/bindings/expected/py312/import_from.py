# INCOMPLETE Python module; marked fallback bodies are not recovered source
# opaque compiler bindings only; imports and values are not recovered source
if False:
    import _ as backend
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 140 code bytes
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
# 000026  CALL 0
# 000034  POP_TOP
# 000036  LOAD_NAME 3 (guard)
# 000038  POP_JUMP_IF_FALSE 8 (to 56)
# 000040  PUSH_NULL
# 000042  LOAD_NAME 5 (cleanup)
# 000044  CALL 0
# 000052  POP_TOP
# 000054  NOP
# 000056  LOAD_CONST 2 (None)
# 000058  LOAD_CONST 2 (None)
# 000060  LOAD_CONST 2 (None)
# 000062  CALL 2
# 000070  POP_TOP
# 000072  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000074  MAKE_FUNCTION 0
# 000076  STORE_NAME 6 (imported)
# 000078  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000080  MAKE_FUNCTION 0
# 000082  STORE_NAME 7 (safe)
# 000084  RETURN_CONST 2 (None)
# 000086  PUSH_EXC_INFO
# 000088  LOAD_NAME 3 (guard)
# 000090  POP_JUMP_IF_FALSE 8 (to 108)
# 000092  PUSH_NULL
# 000094  LOAD_NAME 5 (cleanup)
# 000096  CALL 0
# 000104  POP_TOP
# 000106  RERAISE 0
# 000108  RERAISE 0
# 000110  COPY 3
# 000112  POP_EXCEPT
# 000114  RERAISE 1
# 000116  PUSH_EXC_INFO
# 000118  WITH_EXCEPT_START
# 000120  POP_JUMP_IF_TRUE 1 (to 124)
# 000122  RERAISE 2
# 000124  POP_TOP
# 000126  POP_EXCEPT
# 000128  POP_TOP
# 000130  POP_TOP
# 000132  JUMP_BACKWARD 31 (to 72)
# 000134  COPY 3
# 000136  POP_EXCEPT
# 000138  RERAISE 1
# exception table: 25 encoded bytes (validated)
# exception bytes +0: 89 01 3a 03 8b 07 2b 02 92 0a 3a 03 ab 0c 37 05
# exception bytes +16: b7 03 3a 03 ba 05 41 03 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def imported(value):
    return backend.transform(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
