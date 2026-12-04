# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, manager, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # bare handler crosses an unproven pending cleanup state
    ...
    # CPython 3.10, first line 3; 100 code bytes
    # 000000  LOAD_FAST 1 (manager)
    # 000002  SETUP_WITH 38 (to 80)
    # 000004  POP_TOP
    # 000006  SETUP_FINALLY 6 (to 20)
    # 000008  LOAD_FAST 0 (action)
    # 000010  LOAD_CONST 1 (1)
    # 000012  CALL_FUNCTION 1
    # 000014  POP_TOP
    # 000016  POP_BLOCK
    # 000018  JUMP_FORWARD 19 (to 58)
    # 000020  POP_TOP
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  LOAD_FAST 2 (flag)
    # 000028  POP_JUMP_IF_FALSE 28 (to 56)
    # 000030  LOAD_FAST 0 (action)
    # 000032  LOAD_CONST 2 (2)
    # 000034  CALL_FUNCTION 1
    # 000036  ROT_FOUR
    # 000038  POP_EXCEPT
    # 000040  POP_BLOCK
    # 000042  ROT_TWO
    # 000044  LOAD_CONST 0 (None)
    # 000046  DUP_TOP
    # 000048  DUP_TOP
    # 000050  CALL_FUNCTION 3
    # 000052  POP_TOP
    # 000054  RETURN_VALUE
    # 000056  POP_EXCEPT
    # 000058  LOAD_FAST 0 (action)
    # 000060  LOAD_CONST 3 (3)
    # 000062  CALL_FUNCTION 1
    # 000064  POP_BLOCK
    # 000066  ROT_TWO
    # 000068  LOAD_CONST 0 (None)
    # 000070  DUP_TOP
    # 000072  DUP_TOP
    # 000074  CALL_FUNCTION 3
    # 000076  POP_TOP
    # 000078  RETURN_VALUE
    # 000080  WITH_EXCEPT_START
    # 000082  POP_JUMP_IF_TRUE 43 (to 86)
    # 000084  RERAISE 1
    # 000086  POP_TOP
    # 000088  POP_TOP
    # 000090  POP_TOP
    # 000092  POP_EXCEPT
    # 000094  POP_TOP
    # 000096  LOAD_CONST 0 (None)
    # 000098  RETURN_VALUE
