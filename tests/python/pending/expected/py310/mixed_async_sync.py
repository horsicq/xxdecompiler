# INCOMPLETE Python module; marked fallback bodies are not recovered source
async def acquire(first, second, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # mixed context-manager return lacks a separate header marker
    ...
    # CPython 3.10, first line 5; 134 code bytes
    # 000000  GEN_START 1
    # 000002  LOAD_FAST 0 (first)
    # 000004  BEFORE_ASYNC_WITH
    # 000006  GET_AWAITABLE
    # 000008  LOAD_CONST 0 (None)
    # 000010  YIELD_FROM
    # 000012  SETUP_ASYNC_WITH 47 (to 108)
    # 000014  POP_TOP
    # 000016  LOAD_FAST 1 (second)
    # 000018  SETUP_WITH 25 (to 70)
    # 000020  POP_TOP
    # 000022  LOAD_GLOBAL 0 (use)
    # 000024  LOAD_FAST 2 (value)
    # 000026  CALL_FUNCTION 1
    # 000028  GET_AWAITABLE
    # 000030  LOAD_CONST 0 (None)
    # 000032  YIELD_FROM
    # 000034  POP_BLOCK
    # 000036  ROT_TWO
    # 000038  LOAD_CONST 0 (None)
    # 000040  DUP_TOP
    # 000042  DUP_TOP
    # 000044  CALL_FUNCTION 3
    # 000046  POP_TOP
    # 000048  POP_BLOCK
    # 000050  ROT_TWO
    # 000052  LOAD_CONST 0 (None)
    # 000054  DUP_TOP
    # 000056  DUP_TOP
    # 000058  CALL_FUNCTION 3
    # 000060  GET_AWAITABLE
    # 000062  LOAD_CONST 0 (None)
    # 000064  YIELD_FROM
    # 000066  POP_TOP
    # 000068  RETURN_VALUE
    # 000070  WITH_EXCEPT_START
    # 000072  POP_JUMP_IF_TRUE 38 (to 76)
    # 000074  RERAISE 1
    # 000076  POP_TOP
    # 000078  POP_TOP
    # 000080  POP_TOP
    # 000082  POP_EXCEPT
    # 000084  POP_TOP
    # 000086  POP_BLOCK
    # 000088  LOAD_CONST 0 (None)
    # 000090  DUP_TOP
    # 000092  DUP_TOP
    # 000094  CALL_FUNCTION 3
    # 000096  GET_AWAITABLE
    # 000098  LOAD_CONST 0 (None)
    # 000100  YIELD_FROM
    # 000102  POP_TOP
    # 000104  LOAD_CONST 0 (None)
    # 000106  RETURN_VALUE
    # 000108  WITH_EXCEPT_START
    # 000110  GET_AWAITABLE
    # 000112  LOAD_CONST 0 (None)
    # 000114  YIELD_FROM
    # 000116  POP_JUMP_IF_TRUE 60 (to 120)
    # 000118  RERAISE 1
    # 000120  POP_TOP
    # 000122  POP_TOP
    # 000124  POP_TOP
    # 000126  POP_EXCEPT
    # 000128  POP_TOP
    # 000130  LOAD_CONST 0 (None)
    # 000132  RETURN_VALUE
