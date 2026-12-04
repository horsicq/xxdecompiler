# INCOMPLETE Python module; marked fallback bodies are not recovered source
async def acquire(first, second, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # mixed context-manager return lacks a separate header marker
    ...
    # CPython 3.13, first line 5; 262 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  LOAD_FAST 0 (first)
    # 000008  BEFORE_ASYNC_WITH
    # 000010  GET_AWAITABLE 1
    # 000012  LOAD_CONST 0 (None)
    # 000014  SEND 3 (to 24)
    # 000018  YIELD_VALUE 1
    # 000020  RESUME 3
    # 000022  JUMP_BACKWARD_NO_INTERRUPT 5 (to 14)
    # 000024  END_SEND
    # 000026  POP_TOP
    # 000028  LOAD_FAST 1 (second)
    # 000030  BEFORE_WITH
    # 000032  POP_TOP
    # 000034  LOAD_GLOBAL 1 (use + NULL)
    # 000044  LOAD_FAST 2 (value)
    # 000046  CALL 1
    # 000054  GET_AWAITABLE 0
    # 000056  LOAD_CONST 0 (None)
    # 000058  SEND 3 (to 68)
    # 000062  YIELD_VALUE 1
    # 000064  RESUME 3
    # 000066  JUMP_BACKWARD_NO_INTERRUPT 5 (to 58)
    # 000068  END_SEND
    # 000070  SWAP 2
    # 000072  LOAD_CONST 0 (None)
    # 000074  LOAD_CONST 0 (None)
    # 000076  LOAD_CONST 0 (None)
    # 000078  CALL 2
    # 000086  POP_TOP
    # 000088  SWAP 2
    # 000090  LOAD_CONST 0 (None)
    # 000092  LOAD_CONST 0 (None)
    # 000094  LOAD_CONST 0 (None)
    # 000096  CALL 2
    # 000104  GET_AWAITABLE 2
    # 000106  LOAD_CONST 0 (None)
    # 000108  SEND 3 (to 118)
    # 000112  YIELD_VALUE 1
    # 000114  RESUME 3
    # 000116  JUMP_BACKWARD_NO_INTERRUPT 5 (to 108)
    # 000118  END_SEND
    # 000120  POP_TOP
    # 000122  RETURN_VALUE
    # 000124  CLEANUP_THROW
    # 000126  JUMP_BACKWARD_NO_INTERRUPT 52 (to 24)
    # 000128  CLEANUP_THROW
    # 000130  JUMP_BACKWARD_NO_INTERRUPT 32 (to 68)
    # 000132  CLEANUP_THROW
    # 000134  JUMP_BACKWARD_NO_INTERRUPT 9 (to 118)
    # 000136  PUSH_EXC_INFO
    # 000138  WITH_EXCEPT_START
    # 000140  TO_BOOL
    # 000148  POP_JUMP_IF_TRUE 1 (to 154)
    # 000152  RERAISE 2
    # 000154  POP_TOP
    # 000156  POP_EXCEPT
    # 000158  POP_TOP
    # 000160  POP_TOP
    # 000162  JUMP_FORWARD 3 (to 170)
    # 000164  COPY 3
    # 000166  POP_EXCEPT
    # 000168  RERAISE 1
    # 000170  LOAD_CONST 0 (None)
    # 000172  LOAD_CONST 0 (None)
    # 000174  LOAD_CONST 0 (None)
    # 000176  CALL 2
    # 000184  GET_AWAITABLE 2
    # 000186  LOAD_CONST 0 (None)
    # 000188  SEND 4 (to 200)
    # 000192  YIELD_VALUE 1
    # 000194  RESUME 3
    # 000196  JUMP_BACKWARD_NO_INTERRUPT 5 (to 188)
    # 000198  CLEANUP_THROW
    # 000200  END_SEND
    # 000202  POP_TOP
    # 000204  RETURN_CONST 0 (None)
    # 000206  PUSH_EXC_INFO
    # 000208  WITH_EXCEPT_START
    # 000210  GET_AWAITABLE 2
    # 000212  LOAD_CONST 0 (None)
    # 000214  SEND 4 (to 226)
    # 000218  YIELD_VALUE 1
    # 000220  RESUME 3
    # 000222  JUMP_BACKWARD_NO_INTERRUPT 5 (to 214)
    # 000224  CLEANUP_THROW
    # 000226  END_SEND
    # 000228  TO_BOOL
    # 000236  POP_JUMP_IF_TRUE 1 (to 242)
    # 000240  RERAISE 2
    # 000242  POP_TOP
    # 000244  POP_EXCEPT
    # 000246  POP_TOP
    # 000248  POP_TOP
    # 000250  RETURN_CONST 0 (None)
    # 000252  COPY 3
    # 000254  POP_EXCEPT
    # 000256  RERAISE 1
    # 000258  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000260  RERAISE 1
    # exception table: 120 encoded bytes (validated)
    # exception bytes +0: 82 07 42 01 01 89 01 3e 06 8a 03 42 01 01 8d 03
    # exception bytes +16: 41 27 03 90 0f 41 04 05 9f 01 41 00 08 a0 03 41
    # exception bytes +32: 04 05 a3 09 41 27 03 ac 0c 42 01 01 b8 01 41 02
    # exception bytes +48: 06 b9 06 42 01 01 c1 00 01 41 04 05 c1 02 01 42
    # exception bytes +64: 01 01 c1 04 0a 41 12 09 c1 0e 07 41 27 03 c1 15
    # exception bytes +80: 0b 42 01 01 c1 20 01 41 23 04 c1 21 06 42 01 01
    # exception bytes +96: c1 27 06 41 3e 07 c1 2d 01 41 30 0c c1 2e 0c 41
    # exception bytes +112: 3e 07 c1 3a 07 42 01 01
