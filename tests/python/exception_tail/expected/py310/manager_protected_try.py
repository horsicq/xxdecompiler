# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, manager):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 3; 98 code bytes
    # 000000  SETUP_FINALLY 32 (to 66)
    # 000002  LOAD_FAST 1 (manager)
    # 000004  SETUP_WITH 12 (to 30)
    # 000006  POP_TOP
    # 000008  LOAD_FAST 0 (action)
    # 000010  LOAD_CONST 1 (1)
    # 000012  CALL_FUNCTION 1
    # 000014  POP_TOP
    # 000016  POP_BLOCK
    # 000018  LOAD_CONST 0 (None)
    # 000020  DUP_TOP
    # 000022  DUP_TOP
    # 000024  CALL_FUNCTION 3
    # 000026  POP_TOP
    # 000028  JUMP_FORWARD 13 (to 56)
    # 000030  WITH_EXCEPT_START
    # 000032  POP_JUMP_IF_TRUE 18 (to 36)
    # 000034  RERAISE 1
    # 000036  POP_TOP
    # 000038  POP_TOP
    # 000040  POP_TOP
    # 000042  POP_EXCEPT
    # 000044  POP_TOP
    # 000046  POP_BLOCK
    # 000048  LOAD_FAST 0 (action)
    # 000050  LOAD_CONST 3 (3)
    # 000052  CALL_FUNCTION 1
    # 000054  RETURN_VALUE
    # 000056  POP_BLOCK
    # 000058  LOAD_FAST 0 (action)
    # 000060  LOAD_CONST 3 (3)
    # 000062  CALL_FUNCTION 1
    # 000064  RETURN_VALUE
    # 000066  DUP_TOP
    # 000068  LOAD_GLOBAL 0 (OSError)
    # 000070  JUMP_IF_NOT_EXC_MATCH 48 (to 96)
    # 000072  POP_TOP
    # 000074  POP_TOP
    # 000076  POP_TOP
    # 000078  LOAD_FAST 0 (action)
    # 000080  LOAD_CONST 2 (2)
    # 000082  CALL_FUNCTION 1
    # 000084  POP_TOP
    # 000086  POP_EXCEPT
    # 000088  LOAD_FAST 0 (action)
    # 000090  LOAD_CONST 3 (3)
    # 000092  CALL_FUNCTION 1
    # 000094  RETURN_VALUE
    # 000096  RERAISE 0
