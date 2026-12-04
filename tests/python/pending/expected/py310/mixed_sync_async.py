# INCOMPLETE Python module; marked fallback bodies are not recovered source
async def acquire(first, second, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # mixed context-manager return lacks a separate header marker
    ...
    # CPython 3.10, first line 5; 128 code bytes
    # 000000  GEN_START 1
    # 000002  LOAD_FAST 0 (first)
    # 000004  SETUP_WITH 51 (to 108)
    # 000006  POP_TOP
    # 000008  LOAD_FAST 1 (second)
    # 000010  BEFORE_ASYNC_WITH
    # 000012  GET_AWAITABLE
    # 000014  LOAD_CONST 0 (None)
    # 000016  YIELD_FROM
    # 000018  SETUP_ASYNC_WITH 25 (to 70)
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
    # 000046  GET_AWAITABLE
    # 000048  LOAD_CONST 0 (None)
    # 000050  YIELD_FROM
    # 000052  POP_TOP
    # 000054  POP_BLOCK
    # 000056  ROT_TWO
    # 000058  LOAD_CONST 0 (None)
    # 000060  DUP_TOP
    # 000062  DUP_TOP
    # 000064  CALL_FUNCTION 3
    # 000066  POP_TOP
    # 000068  RETURN_VALUE
    # 000070  WITH_EXCEPT_START
    # 000072  GET_AWAITABLE
    # 000074  LOAD_CONST 0 (None)
    # 000076  YIELD_FROM
    # 000078  POP_JUMP_IF_TRUE 41 (to 82)
    # 000080  RERAISE 1
    # 000082  POP_TOP
    # 000084  POP_TOP
    # 000086  POP_TOP
    # 000088  POP_EXCEPT
    # 000090  POP_TOP
    # 000092  POP_BLOCK
    # 000094  LOAD_CONST 0 (None)
    # 000096  DUP_TOP
    # 000098  DUP_TOP
    # 000100  CALL_FUNCTION 3
    # 000102  POP_TOP
    # 000104  LOAD_CONST 0 (None)
    # 000106  RETURN_VALUE
    # 000108  WITH_EXCEPT_START
    # 000110  POP_JUMP_IF_TRUE 57 (to 114)
    # 000112  RERAISE 1
    # 000114  POP_TOP
    # 000116  POP_TOP
    # 000118  POP_TOP
    # 000120  POP_EXCEPT
    # 000122  POP_TOP
    # 000124  LOAD_CONST 0 (None)
    # 000126  RETURN_VALUE
