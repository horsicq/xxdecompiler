# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, manager, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # bare handler crosses an unproven pending cleanup state
    ...
    # CPython 3.12, first line 3; 140 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (manager)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  NOP
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 0 (action)
    # 000014  LOAD_CONST 1 (1)
    # 000016  CALL 1
    # 000024  POP_TOP
    # 000026  PUSH_NULL
    # 000028  LOAD_FAST 0 (action)
    # 000030  LOAD_CONST 3 (3)
    # 000032  CALL 1
    # 000040  SWAP 2
    # 000042  LOAD_CONST 0 (None)
    # 000044  LOAD_CONST 0 (None)
    # 000046  LOAD_CONST 0 (None)
    # 000048  CALL 2
    # 000056  POP_TOP
    # 000058  RETURN_VALUE
    # 000060  PUSH_EXC_INFO
    # 000062  POP_TOP
    # 000064  LOAD_FAST 2 (flag)
    # 000066  POP_JUMP_IF_FALSE 19 (to 106)
    # 000068  PUSH_NULL
    # 000070  LOAD_FAST 0 (action)
    # 000072  LOAD_CONST 2 (2)
    # 000074  CALL 1
    # 000082  SWAP 2
    # 000084  POP_EXCEPT
    # 000086  SWAP 2
    # 000088  LOAD_CONST 0 (None)
    # 000090  LOAD_CONST 0 (None)
    # 000092  LOAD_CONST 0 (None)
    # 000094  CALL 2
    # 000102  POP_TOP
    # 000104  RETURN_VALUE
    # 000106  POP_EXCEPT
    # 000108  JUMP_BACKWARD 42 (to 26)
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
    # 000132  RETURN_CONST 0 (None)
    # 000134  COPY 3
    # 000136  POP_EXCEPT
    # 000138  RERAISE 1
    # exception table: 29 encoded bytes (validated)
    # exception bytes +0: 83 01 3a 03 85 08 1e 02 8d 07 3a 03 9e 0c 37 05
    # exception bytes +16: aa 01 3a 03 b5 05 3a 03 ba 05 41 03 07
