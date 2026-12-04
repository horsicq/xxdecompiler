# INCOMPLETE Python module; marked fallback bodies are not recovered source
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 146 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (guard)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  PUSH_NULL
# 000012  LOAD_NAME 1 (action)
# 000014  CALL 0
# 000022  POP_TOP
# 000024  LOAD_NAME 0 (guard)
# 000026  POP_JUMP_IF_FALSE 8 (to 44)
# 000028  PUSH_NULL
# 000030  LOAD_NAME 2 (cleanup)
# 000032  CALL 0
# 000040  POP_TOP
# 000042  NOP
# 000044  LOAD_CONST 0 (None)
# 000046  LOAD_CONST 0 (None)
# 000048  LOAD_CONST 0 (None)
# 000050  CALL 2
# 000058  POP_TOP
# 000060  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000062  MAKE_FUNCTION 0
# 000064  STORE_NAME 3 (protected_return)
# 000066  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000068  MAKE_FUNCTION 0
# 000070  STORE_NAME 4 (protected_store)
# 000072  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000074  MAKE_FUNCTION 0
# 000076  STORE_NAME 5 (protected_else)
# 000078  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000080  MAKE_FUNCTION 0
# 000082  STORE_NAME 6 (protected_bare)
# 000084  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000086  MAKE_FUNCTION 0
# 000088  STORE_NAME 7 (protected_loop_marker)
# 000090  RETURN_CONST 0 (None)
# 000092  PUSH_EXC_INFO
# 000094  LOAD_NAME 0 (guard)
# 000096  POP_JUMP_IF_FALSE 8 (to 114)
# 000098  PUSH_NULL
# 000100  LOAD_NAME 2 (cleanup)
# 000102  CALL 0
# 000110  POP_TOP
# 000112  RERAISE 0
# 000114  RERAISE 0
# 000116  COPY 3
# 000118  POP_EXCEPT
# 000120  RERAISE 1
# 000122  PUSH_EXC_INFO
# 000124  WITH_EXCEPT_START
# 000126  POP_JUMP_IF_TRUE 1 (to 130)
# 000128  RERAISE 2
# 000130  POP_TOP
# 000132  POP_EXCEPT
# 000134  POP_TOP
# 000136  POP_TOP
# 000138  JUMP_BACKWARD 40 (to 60)
# 000140  COPY 3
# 000142  POP_EXCEPT
# 000144  RERAISE 1
# exception table: 25 encoded bytes (validated)
# exception bytes +0: 83 01 3d 03 85 07 2e 02 8c 0a 3d 03 ae 0c 3a 05
# exception bytes +16: ba 03 3d 03 bd 05 41 06 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected_return(value):
    try:
        return value + 1
    except ValueError:
        return 0
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected_store(value):
    try:
        result = transform(value)
    except ValueError:
        result = value
    return result
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected_else(value):
    try:
        transform(value)
    except ValueError:
        return 0
    else:
        return value + 1
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected_bare(value):
    try:
        return transform(value)
    except:
        return value
# FALLBACK detached definition; defaults, annotations, decorators and bases unknown
def protected_loop_marker(obj):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.12, first line 42; 92 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (obj)
    # 000008  LOAD_ATTR 1 (NULL|self + next)
    # 000028  CALL 0
    # 000036  STORE_FAST 1 (value)
    # 000038  LOAD_GLOBAL 5 (NULL + consume)
    # 000048  LOAD_FAST 1 (value)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  JUMP_BACKWARD 29 (to 4)
    # 000062  PUSH_EXC_INFO
    # 000064  LOAD_GLOBAL 2 (ValueError)
    # 000074  CHECK_EXC_MATCH
    # 000076  POP_JUMP_IF_FALSE 3 (to 84)
    # 000078  POP_TOP
    # 000080  POP_EXCEPT
    # 000082  JUMP_BACKWARD 41 (to 2)
    # 000084  RERAISE 0
    # 000086  COPY 3
    # 000088  POP_EXCEPT
    # 000090  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 10 1f 00 9f 09 2b 03 aa 01 2b 03
