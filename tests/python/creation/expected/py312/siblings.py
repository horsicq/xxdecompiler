# INCOMPLETE Python module; marked fallback bodies are not recovered source
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 152 code bytes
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
# 000060  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000062  MAKE_FUNCTION 0
# 000064  STORE_NAME 4 (repeated)
# 000066  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000068  MAKE_FUNCTION 0
# 000070  STORE_NAME 4 (repeated)
# 000072  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000074  MAKE_FUNCTION 0
# 000076  STORE_NAME 5 (first)
# 000078  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000080  MAKE_FUNCTION 0
# 000082  STORE_NAME 6 (second)
# 000084  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000086  MAKE_FUNCTION 0
# 000088  STORE_NAME 7 (partly_opaque)
# 000090  LOAD_CONST 6 (<marshal kind 19, count 0>)
# 000092  MAKE_FUNCTION 0
# 000094  STORE_NAME 7 (partly_opaque)
# 000096  RETURN_CONST 0 (None)
# 000098  PUSH_EXC_INFO
# 000100  LOAD_NAME 2 (needs_release)
# 000102  POP_JUMP_IF_FALSE 8 (to 120)
# 000104  PUSH_NULL
# 000106  LOAD_NAME 3 (release_resource)
# 000108  CALL 0
# 000116  POP_TOP
# 000118  RERAISE 0
# 000120  RERAISE 0
# 000122  COPY 3
# 000124  POP_EXCEPT
# 000126  RERAISE 1
# 000128  PUSH_EXC_INFO
# 000130  WITH_EXCEPT_START
# 000132  POP_JUMP_IF_TRUE 1 (to 136)
# 000134  RERAISE 2
# 000136  POP_TOP
# 000138  POP_EXCEPT
# 000140  POP_TOP
# 000142  POP_TOP
# 000144  JUMP_BACKWARD 43 (to 60)
# 000146  COPY 3
# 000148  POP_EXCEPT
# 000150  RERAISE 1
# exception table: 29 encoded bytes (validated)
# exception bytes +0: 83 01 41 00 03 85 07 31 02 8c 0a 41 00 03 b1 0c
# exception bytes +16: 3d 05 bd 03 41 00 03 c1 00 05 41 09 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def repeated(value):
    return value + 1
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def repeated(value):
    return value + 2
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
(lambda value: value + 3)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
(lambda value: value + 4)
# FALLBACK detached definition; defaults, annotations, decorators and bases unknown
def partly_opaque(value):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.12, first line 19; 162 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 0 (resource)
    # 000012  BEFORE_WITH
    # 000014  POP_TOP
    # 000016  NOP
    # 000018  LOAD_GLOBAL 3 (NULL + unknown_action)
    # 000028  CALL 0
    # 000036  POP_TOP
    # 000038  LOAD_GLOBAL 4 (needs_release)
    # 000048  POP_JUMP_IF_FALSE 11 (to 72)
    # 000050  LOAD_GLOBAL 7 (NULL + release_resource)
    # 000060  CALL 0
    # 000068  POP_TOP
    # 000070  NOP
    # 000072  LOAD_CONST 0 (None)
    # 000074  LOAD_CONST 0 (None)
    # 000076  LOAD_CONST 0 (None)
    # 000078  CALL 2
    # 000086  POP_TOP
    # 000088  LOAD_FAST 0 (value)
    # 000090  RETURN_VALUE
    # 000092  PUSH_EXC_INFO
    # 000094  LOAD_GLOBAL 4 (needs_release)
    # 000104  POP_JUMP_IF_FALSE 11 (to 128)
    # 000106  LOAD_GLOBAL 7 (NULL + release_resource)
    # 000116  CALL 0
    # 000124  POP_TOP
    # 000126  RERAISE 0
    # 000128  RERAISE 0
    # 000130  COPY 3
    # 000132  POP_EXCEPT
    # 000134  RERAISE 1
    # 000136  PUSH_EXC_INFO
    # 000138  WITH_EXCEPT_START
    # 000140  POP_JUMP_IF_TRUE 1 (to 144)
    # 000142  RERAISE 2
    # 000144  POP_TOP
    # 000146  POP_EXCEPT
    # 000148  POP_TOP
    # 000150  POP_TOP
    # 000152  LOAD_FAST 0 (value)
    # 000154  RETURN_VALUE
    # 000156  COPY 3
    # 000158  POP_EXCEPT
    # 000160  RERAISE 1
    # exception table: 31 encoded bytes (validated)
    # exception bytes +0: 87 01 41 04 03 89 0a 2e 02 93 11 41 04 03 ae 13
    # exception bytes +16: 41 01 05 c1 01 03 41 04 03 c1 04 05 41 0e 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def partly_opaque(value):
    return value + 5
