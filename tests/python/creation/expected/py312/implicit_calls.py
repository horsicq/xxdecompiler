# INCOMPLETE Python module; marked fallback bodies are not recovered source
# opaque compiler bindings only; imports and values are not recovered source
if False:
    import _ as service
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 136 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 0 (0)
# 000004  LOAD_CONST 1 (None)
# 000006  IMPORT_NAME 0 (imaginary_package)
# 000008  STORE_NAME 1 (service)
# 000010  LOAD_NAME 2 (resource)
# 000012  BEFORE_WITH
# 000014  POP_TOP
# 000016  NOP
# 000018  PUSH_NULL
# 000020  LOAD_NAME 3 (unknown_action)
# 000022  CALL 0
# 000030  POP_TOP
# 000032  LOAD_NAME 4 (needs_release)
# 000034  POP_JUMP_IF_FALSE 8 (to 52)
# 000036  PUSH_NULL
# 000038  LOAD_NAME 5 (release_resource)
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
# 000072  STORE_NAME 6 (opaque)
# 000074  RETURN_CONST 1 (None)
# 000076  PUSH_EXC_INFO
# 000078  LOAD_NAME 4 (needs_release)
# 000080  POP_JUMP_IF_FALSE 8 (to 98)
# 000082  PUSH_NULL
# 000084  LOAD_NAME 5 (release_resource)
# 000086  CALL 0
# 000094  POP_TOP
# 000096  RERAISE 0
# 000098  RERAISE 0
# 000100  COPY 3
# 000102  POP_EXCEPT
# 000104  RERAISE 1
# 000106  PUSH_EXC_INFO
# 000108  WITH_EXCEPT_START
# 000110  POP_JUMP_IF_TRUE 1 (to 114)
# 000112  RERAISE 2
# 000114  POP_TOP
# 000116  POP_EXCEPT
# 000118  POP_TOP
# 000120  POP_TOP
# 000122  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000124  MAKE_FUNCTION 0
# 000126  STORE_NAME 6 (opaque)
# 000128  RETURN_CONST 1 (None)
# 000130  COPY 3
# 000132  POP_EXCEPT
# 000134  RERAISE 1
# exception table: 25 encoded bytes (validated)
# exception bytes +0: 87 01 35 03 89 07 26 02 90 0a 35 03 a6 0c 32 05
# exception bytes +16: b2 03 35 03 b5 05 41 01 07
# FALLBACK detached definition; defaults, annotations, decorators and bases unknown
def opaque(captured, values):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        captured = None
    # CPython 3.12, first line 12; 180 code bytes
    # 000000  MAKE_CELL 0 (captured)
    # 000002  RESUME 0
    # 000004  LOAD_GLOBAL 0 (resource)
    # 000014  BEFORE_WITH
    # 000016  POP_TOP
    # 000018  NOP
    # 000020  LOAD_GLOBAL 3 (NULL + unknown_action)
    # 000030  CALL 0
    # 000038  POP_TOP
    # 000040  LOAD_GLOBAL 4 (needs_release)
    # 000050  POP_JUMP_IF_FALSE 11 (to 74)
    # 000052  LOAD_GLOBAL 7 (NULL + release_resource)
    # 000062  CALL 0
    # 000070  POP_TOP
    # 000072  NOP
    # 000074  LOAD_CONST 0 (None)
    # 000076  LOAD_CONST 0 (None)
    # 000078  LOAD_CONST 0 (None)
    # 000080  CALL 2
    # 000088  POP_TOP
    # 000090  LOAD_CLOSURE 0 (captured)
    # 000092  BUILD_TUPLE 1
    # 000094  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000096  MAKE_FUNCTION 8 (closure)
    # 000098  LOAD_FAST 1 (values)
    # 000100  GET_ITER
    # 000102  CALL 0
    # 000110  RETURN_VALUE
    # 000112  PUSH_EXC_INFO
    # 000114  LOAD_GLOBAL 4 (needs_release)
    # 000124  POP_JUMP_IF_FALSE 11 (to 148)
    # 000126  LOAD_GLOBAL 7 (NULL + release_resource)
    # 000136  CALL 0
    # 000144  POP_TOP
    # 000146  RERAISE 0
    # 000148  RERAISE 0
    # 000150  COPY 3
    # 000152  POP_EXCEPT
    # 000154  RERAISE 1
    # 000156  PUSH_EXC_INFO
    # 000158  WITH_EXCEPT_START
    # 000160  POP_JUMP_IF_TRUE 1 (to 164)
    # 000162  RERAISE 2
    # 000164  POP_TOP
    # 000166  POP_EXCEPT
    # 000168  POP_TOP
    # 000170  POP_TOP
    # 000172  JUMP_BACKWARD 42 (to 90)
    # 000174  COPY 3
    # 000176  POP_EXCEPT
    # 000178  RERAISE 1
    # exception table: 31 encoded bytes (validated)
    # exception bytes +0: 88 01 41 0e 03 8a 0a 38 02 94 11 41 0e 03 b8 13
    # exception bytes +16: 41 0b 05 c1 0b 03 41 0e 03 c1 0e 05 41 17 07
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    (service.path.combine(service.encode(item), captured) for item in ())
