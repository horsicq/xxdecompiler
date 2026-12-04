# INCOMPLETE Python module; marked fallback bodies are not recovered source
# opaque compiler bindings only; imports and values are not recovered source
if False:
    import _ as backend
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 136 code bytes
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
# 000068  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000070  MAKE_FUNCTION 0
# 000072  STORE_NAME 5 (imported)
# 000074  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000076  MAKE_FUNCTION 0
# 000078  STORE_NAME 6 (safe)
# 000080  RETURN_CONST 1 (None)
# 000082  PUSH_EXC_INFO
# 000084  LOAD_NAME 2 (guard)
# 000086  POP_JUMP_IF_FALSE 8 (to 104)
# 000088  PUSH_NULL
# 000090  LOAD_NAME 4 (cleanup)
# 000092  CALL 0
# 000100  POP_TOP
# 000102  RERAISE 0
# 000104  RERAISE 0
# 000106  COPY 3
# 000108  POP_EXCEPT
# 000110  RERAISE 1
# 000112  PUSH_EXC_INFO
# 000114  WITH_EXCEPT_START
# 000116  POP_JUMP_IF_TRUE 1 (to 120)
# 000118  RERAISE 2
# 000120  POP_TOP
# 000122  POP_EXCEPT
# 000124  POP_TOP
# 000126  POP_TOP
# 000128  JUMP_BACKWARD 31 (to 68)
# 000130  COPY 3
# 000132  POP_EXCEPT
# 000134  RERAISE 1
# exception table: 25 encoded bytes (validated)
# exception bytes +0: 87 01 38 03 89 07 29 02 90 0a 38 03 a9 0c 35 05
# exception bytes +16: b5 03 38 03 b8 05 41 01 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def imported(value):
    'A compiler-folded anchor reuses this existing docstring constant.'
    return backend.transform(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
