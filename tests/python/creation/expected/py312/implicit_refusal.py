# INCOMPLETE Python module; marked fallback bodies are not recovered source
import imaginary_package as service
def opaque(values):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.12, first line 5; 200 code bytes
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
    # 000088  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000090  MAKE_FUNCTION 0
    # 000092  LOAD_FAST 0 (values)
    # 000094  GET_ITER
    # 000096  CALL 0
    # 000104  STORE_FAST 1 (first)
    # 000106  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000108  MAKE_FUNCTION 0
    # 000110  LOAD_FAST 0 (values)
    # 000112  GET_ITER
    # 000114  CALL 0
    # 000122  STORE_FAST 2 (second)
    # 000124  LOAD_FAST 1 (first)
    # 000126  LOAD_FAST 2 (second)
    # 000128  BUILD_TUPLE 2
    # 000130  RETURN_VALUE
    # 000132  PUSH_EXC_INFO
    # 000134  LOAD_GLOBAL 4 (needs_release)
    # 000144  POP_JUMP_IF_FALSE 11 (to 168)
    # 000146  LOAD_GLOBAL 7 (NULL + release_resource)
    # 000156  CALL 0
    # 000164  POP_TOP
    # 000166  RERAISE 0
    # 000168  RERAISE 0
    # 000170  COPY 3
    # 000172  POP_EXCEPT
    # 000174  RERAISE 1
    # 000176  PUSH_EXC_INFO
    # 000178  WITH_EXCEPT_START
    # 000180  POP_JUMP_IF_TRUE 1 (to 184)
    # 000182  RERAISE 2
    # 000184  POP_TOP
    # 000186  POP_EXCEPT
    # 000188  POP_TOP
    # 000190  POP_TOP
    # 000192  JUMP_BACKWARD 53 (to 88)
    # 000194  COPY 3
    # 000196  POP_EXCEPT
    # 000198  RERAISE 1
    # exception table: 33 encoded bytes (validated)
    # exception bytes +0: 87 01 41 18 03 89 0a 41 02 02 93 11 41 18 03 c1
    # exception bytes +16: 02 13 41 15 05 c1 15 03 41 18 03 c1 18 05 41 21
    # exception bytes +32: 07
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    (service.transform(item) for item in ())
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    (item + 1 for item in ())
