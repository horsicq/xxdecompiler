# INCOMPLETE Python module; marked fallback bodies are not recovered source
async def acquire(first, second, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # mixed context-manager return lacks a separate header marker
    ...
    # CPython 3.12, first line 5; 242 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  LOAD_FAST 0 (first)
    # 000008  BEFORE_ASYNC_WITH
    # 000010  GET_AWAITABLE 1
    # 000012  LOAD_CONST 0 (None)
    # 000014  SEND 3 (to 24)
    # 000018  YIELD_VALUE 2
    # 000020  RESUME 3
    # 000022  JUMP_BACKWARD_NO_INTERRUPT 5 (to 14)
    # 000024  END_SEND
    # 000026  POP_TOP
    # 000028  LOAD_FAST 1 (second)
    # 000030  BEFORE_WITH
    # 000032  POP_TOP
    # 000034  LOAD_GLOBAL 1 (NULL + use)
    # 000044  LOAD_FAST 2 (value)
    # 000046  CALL 1
    # 000054  GET_AWAITABLE 0
    # 000056  LOAD_CONST 0 (None)
    # 000058  SEND 3 (to 68)
    # 000062  YIELD_VALUE 4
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
    # 000112  YIELD_VALUE 2
    # 000114  RESUME 3
    # 000116  JUMP_BACKWARD_NO_INTERRUPT 5 (to 108)
    # 000118  END_SEND
    # 000120  POP_TOP
    # 000122  RETURN_VALUE
    # 000124  CLEANUP_THROW
    # 000126  JUMP_BACKWARD 52 (to 24)
    # 000128  CLEANUP_THROW
    # 000130  JUMP_BACKWARD 32 (to 68)
    # 000132  CLEANUP_THROW
    # 000134  JUMP_BACKWARD 9 (to 118)
    # 000136  PUSH_EXC_INFO
    # 000138  WITH_EXCEPT_START
    # 000140  POP_JUMP_IF_TRUE 1 (to 144)
    # 000142  RERAISE 2
    # 000144  POP_TOP
    # 000146  POP_EXCEPT
    # 000148  POP_TOP
    # 000150  POP_TOP
    # 000152  JUMP_FORWARD 3 (to 160)
    # 000154  COPY 3
    # 000156  POP_EXCEPT
    # 000158  RERAISE 1
    # 000160  LOAD_CONST 0 (None)
    # 000162  LOAD_CONST 0 (None)
    # 000164  LOAD_CONST 0 (None)
    # 000166  CALL 2
    # 000174  GET_AWAITABLE 2
    # 000176  LOAD_CONST 0 (None)
    # 000178  SEND 4 (to 190)
    # 000182  YIELD_VALUE 2
    # 000184  RESUME 3
    # 000186  JUMP_BACKWARD_NO_INTERRUPT 5 (to 178)
    # 000188  CLEANUP_THROW
    # 000190  END_SEND
    # 000192  POP_TOP
    # 000194  RETURN_CONST 0 (None)
    # 000196  PUSH_EXC_INFO
    # 000198  WITH_EXCEPT_START
    # 000200  GET_AWAITABLE 2
    # 000202  LOAD_CONST 0 (None)
    # 000204  SEND 4 (to 216)
    # 000208  YIELD_VALUE 3
    # 000210  RESUME 3
    # 000212  JUMP_BACKWARD_NO_INTERRUPT 5 (to 204)
    # 000214  CLEANUP_THROW
    # 000216  END_SEND
    # 000218  POP_JUMP_IF_TRUE 1 (to 222)
    # 000220  RERAISE 2
    # 000222  POP_TOP
    # 000224  POP_EXCEPT
    # 000226  POP_TOP
    # 000228  POP_TOP
    # 000230  RETURN_CONST 0 (None)
    # 000232  COPY 3
    # 000234  POP_EXCEPT
    # 000236  RERAISE 1
    # 000238  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000240  RERAISE 1
    # exception table: 120 encoded bytes (validated)
    # exception bytes +0: 82 07 41 37 01 89 01 3e 06 8a 03 41 37 01 8d 03
    # exception bytes +16: 41 22 03 90 0f 41 04 05 9f 01 41 00 08 a0 03 41
    # exception bytes +32: 04 05 a3 09 41 22 03 ac 0c 41 37 01 b8 01 41 02
    # exception bytes +48: 06 b9 06 41 37 01 c1 00 01 41 04 05 c1 02 01 41
    # exception bytes +64: 37 01 c1 04 05 41 0d 09 c1 09 07 41 22 03 c1 10
    # exception bytes +80: 0b 41 37 01 c1 1b 01 41 1e 04 c1 1c 06 41 37 01
    # exception bytes +96: c1 22 06 41 34 07 c1 28 01 41 2b 0c c1 29 07 41
    # exception bytes +112: 34 07 c1 30 07 41 37 01
