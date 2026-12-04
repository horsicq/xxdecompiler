# INCOMPLETE Python module; marked fallback bodies are not recovered source
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 140 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 0 (<marshal kind 19, count 0>)
# 000004  MAKE_FUNCTION 0
# 000006  STORE_NAME 0 (outer)
# 000008  LOAD_NAME 1 (resource)
# 000010  BEFORE_WITH
# 000012  POP_TOP
# 000014  NOP
# 000016  PUSH_NULL
# 000018  LOAD_NAME 2 (unknown_action)
# 000020  CALL 0
# 000028  POP_TOP
# 000030  LOAD_NAME 3 (needs_release)
# 000032  POP_JUMP_IF_FALSE 8 (to 50)
# 000034  PUSH_NULL
# 000036  LOAD_NAME 4 (release_resource)
# 000038  CALL 0
# 000046  POP_TOP
# 000048  NOP
# 000050  LOAD_CONST 1 (None)
# 000052  LOAD_CONST 1 (None)
# 000054  LOAD_CONST 1 (None)
# 000056  CALL 2
# 000064  POP_TOP
# 000066  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000068  MAKE_FUNCTION 0
# 000070  LOAD_NAME 5 (values)
# 000072  GET_ITER
# 000074  CALL 0
# 000082  STORE_NAME 6 (detached_generator)
# 000084  RETURN_CONST 1 (None)
# 000086  PUSH_EXC_INFO
# 000088  LOAD_NAME 3 (needs_release)
# 000090  POP_JUMP_IF_FALSE 8 (to 108)
# 000092  PUSH_NULL
# 000094  LOAD_NAME 4 (release_resource)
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
# 000132  JUMP_BACKWARD 34 (to 66)
# 000134  COPY 3
# 000136  POP_EXCEPT
# 000138  RERAISE 1
# exception table: 25 encoded bytes (validated)
# exception bytes +0: 86 01 3a 03 88 07 2b 02 8f 0a 3a 03 ab 0c 37 05
# exception bytes +16: b7 03 3a 03 ba 05 41 03 07
# FALLBACK detached definition; defaults, annotations, decorators and bases unknown
def outer(seed):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        seed = None
    # CPython 3.12, first line 3; 396 code bytes
    # 000000  MAKE_CELL 0 (seed)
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
    # 000090  LOAD_CLOSURE 0 (seed)
    # 000092  BUILD_TUPLE 1
    # 000094  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000096  MAKE_FUNCTION 8 (closure)
    # 000098  LOAD_GLOBAL 8 (source)
    # 000108  GET_ITER
    # 000110  CALL 0
    # 000118  STORE_FAST 1 (first)
    # 000120  LOAD_CLOSURE 0 (seed)
    # 000122  BUILD_TUPLE 1
    # 000124  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000126  MAKE_FUNCTION 8 (closure)
    # 000128  LOAD_GLOBAL 8 (source)
    # 000138  GET_ITER
    # 000140  CALL 0
    # 000148  STORE_FAST 2 (second)
    # 000150  LOAD_GLOBAL 8 (source)
    # 000160  GET_ITER
    # 000162  LOAD_FAST_AND_CLEAR 3 (value)
    # 000164  SWAP 2
    # 000166  BUILD_LIST 0
    # 000168  SWAP 2
    # 000170  FOR_ITER 7 (to 188)
    # 000174  STORE_FAST 3 (value)
    # 000176  LOAD_FAST 3 (value)
    # 000178  LOAD_DEREF 0 (seed)
    # 000180  BINARY_OP 0 (+)
    # 000184  LIST_APPEND 2
    # 000186  JUMP_BACKWARD 9 (to 170)
    # 000188  END_FOR
    # 000190  STORE_FAST 4 (collected)
    # 000192  STORE_FAST 3 (value)
    # 000194  LOAD_GLOBAL 8 (source)
    # 000204  GET_ITER
    # 000206  LOAD_FAST_AND_CLEAR 3 (value)
    # 000208  SWAP 2
    # 000210  BUILD_MAP 0
    # 000212  SWAP 2
    # 000214  FOR_ITER 8 (to 234)
    # 000218  STORE_FAST 3 (value)
    # 000220  LOAD_FAST 3 (value)
    # 000222  LOAD_FAST 3 (value)
    # 000224  LOAD_DEREF 0 (seed)
    # 000226  BINARY_OP 0 (+)
    # 000230  MAP_ADD 2
    # 000232  JUMP_BACKWARD 10 (to 214)
    # 000234  END_FOR
    # 000236  STORE_FAST 5 (mapped)
    # 000238  STORE_FAST 3 (value)
    # 000240  LOAD_GLOBAL 8 (source)
    # 000250  GET_ITER
    # 000252  LOAD_FAST_AND_CLEAR 3 (value)
    # 000254  SWAP 2
    # 000256  BUILD_SET 0
    # 000258  SWAP 2
    # 000260  FOR_ITER 7 (to 278)
    # 000264  STORE_FAST 3 (value)
    # 000266  LOAD_FAST 3 (value)
    # 000268  LOAD_DEREF 0 (seed)
    # 000270  BINARY_OP 0 (+)
    # 000274  SET_ADD 2
    # 000276  JUMP_BACKWARD 9 (to 260)
    # 000278  END_FOR
    # 000280  STORE_FAST 6 (unique)
    # 000282  STORE_FAST 3 (value)
    # 000284  LOAD_FAST 1 (first)
    # 000286  LOAD_FAST 2 (second)
    # 000288  LOAD_FAST 4 (collected)
    # 000290  LOAD_FAST 5 (mapped)
    # 000292  LOAD_FAST 6 (unique)
    # 000294  BUILD_TUPLE 5
    # 000296  RETURN_VALUE
    # 000298  PUSH_EXC_INFO
    # 000300  LOAD_GLOBAL 4 (needs_release)
    # 000310  POP_JUMP_IF_FALSE 11 (to 334)
    # 000312  LOAD_GLOBAL 7 (NULL + release_resource)
    # 000322  CALL 0
    # 000330  POP_TOP
    # 000332  RERAISE 0
    # 000334  RERAISE 0
    # 000336  COPY 3
    # 000338  POP_EXCEPT
    # 000340  RERAISE 1
    # 000342  PUSH_EXC_INFO
    # 000344  WITH_EXCEPT_START
    # 000346  POP_JUMP_IF_TRUE 1 (to 350)
    # 000348  RERAISE 2
    # 000350  POP_TOP
    # 000352  POP_EXCEPT
    # 000354  POP_TOP
    # 000356  POP_TOP
    # 000358  JUMP_BACKWARD 135 (to 90)
    # 000360  COPY 3
    # 000362  POP_EXCEPT
    # 000364  RERAISE 1
    # 000366  SWAP 2
    # 000368  POP_TOP
    # 000370  SWAP 2
    # 000372  STORE_FAST 3 (value)
    # 000374  RERAISE 0
    # 000376  SWAP 2
    # 000378  POP_TOP
    # 000380  SWAP 2
    # 000382  STORE_FAST 3 (value)
    # 000384  RERAISE 0
    # 000386  SWAP 2
    # 000388  POP_TOP
    # 000390  SWAP 2
    # 000392  STORE_FAST 3 (value)
    # 000394  RERAISE 0
    # exception table: 51 encoded bytes (validated)
    # exception bytes +0: 88 01 42 2b 03 8a 0a 42 15 02 94 11 42 2b 03 c1
    # exception bytes +16: 13 0c 42 37 04 c1 29 0d 42 3c 04 c2 00 0c 43 01
    # exception bytes +32: 04 c2 15 13 42 28 05 c2 28 03 42 2b 03 c2 2b 05
    # exception bytes +48: 42 34 07
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    (value + seed for value in () if value)
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    (value * seed for value in ())
# detached implicit child; outer iterable is unknown; () is an opaque placeholder
(item + 1 for item in ())
