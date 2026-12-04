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
# 000072  STORE_NAME 5 (shared_arm)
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
# FALLBACK detached definition; defaults, annotations, decorators and bases unknown
def shared_arm(flag, item, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # detached imported call has a shared effectful tail before adjacent implicit returns
    ...
    # CPython 3.12, first line 12; 96 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (NULL + backend)
    # 000012  LOAD_ATTR 2 (report)
    # 000032  CALL 0
    # 000040  POP_TOP
    # 000042  LOAD_FAST 0 (flag)
    # 000044  POP_JUMP_IF_FALSE 22 (to 90)
    # 000046  LOAD_FAST 1 (item)
    # 000048  POP_JUMP_IF_FALSE 19 (to 88)
    # 000050  LOAD_FAST 2 (value)
    # 000052  POP_JUMP_IF_FALSE 3 (to 60)
    # 000054  LOAD_CONST 1 (1)
    # 000056  STORE_FAST 1 (item)
    # 000058  JUMP_FORWARD 11 (to 82)
    # 000060  LOAD_FAST 2 (value)
    # 000062  POP_JUMP_IF_NOT_NONE 3 (to 70)
    # 000064  LOAD_CONST 2 (2)
    # 000066  STORE_FAST 1 (item)
    # 000068  JUMP_FORWARD 6 (to 82)
    # 000070  LOAD_GLOBAL 4 (Failure)
    # 000080  RAISE_VARARGS 1
    # 000082  LOAD_CONST 2 (2)
    # 000084  STORE_FAST 0 (flag)
    # 000086  RETURN_CONST 0 (None)
    # 000088  RETURN_CONST 0 (None)
    # 000090  LOAD_CONST 3 (3)
    # 000092  STORE_FAST 0 (flag)
    # 000094  RETURN_CONST 0 (None)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
