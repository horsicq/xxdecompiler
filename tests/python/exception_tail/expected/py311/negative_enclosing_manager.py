# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, manager, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # bare handler crosses an unproven pending cleanup state
    ...
    # CPython 3.11, first line 3; 174 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (manager)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  NOP
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 0 (action)
    # 000014  LOAD_CONST 1 (1)
    # 000016  PRECALL 1
    # 000020  CALL 1
    # 000030  POP_TOP
    # 000032  JUMP_FORWARD 34 (to 102)
    # 000034  PUSH_EXC_INFO
    # 000036  POP_TOP
    # 000038  LOAD_FAST 2 (flag)
    # 000040  POP_JUMP_FORWARD_IF_FALSE 25 (to 92)
    # 000042  PUSH_NULL
    # 000044  LOAD_FAST 0 (action)
    # 000046  LOAD_CONST 2 (2)
    # 000048  PRECALL 1
    # 000052  CALL 1
    # 000062  SWAP 2
    # 000064  POP_EXCEPT
    # 000066  SWAP 2
    # 000068  LOAD_CONST 0 (None)
    # 000070  LOAD_CONST 0 (None)
    # 000072  LOAD_CONST 0 (None)
    # 000074  PRECALL 2
    # 000078  CALL 2
    # 000088  POP_TOP
    # 000090  RETURN_VALUE
    # 000092  POP_EXCEPT
    # 000094  JUMP_FORWARD 3 (to 102)
    # 000096  COPY 3
    # 000098  POP_EXCEPT
    # 000100  RERAISE 1
    # 000102  PUSH_NULL
    # 000104  LOAD_FAST 0 (action)
    # 000106  LOAD_CONST 3 (3)
    # 000108  PRECALL 1
    # 000112  CALL 1
    # 000122  SWAP 2
    # 000124  LOAD_CONST 0 (None)
    # 000126  LOAD_CONST 0 (None)
    # 000128  LOAD_CONST 0 (None)
    # 000130  PRECALL 2
    # 000134  CALL 2
    # 000144  POP_TOP
    # 000146  RETURN_VALUE
    # 000148  PUSH_EXC_INFO
    # 000150  WITH_EXCEPT_START
    # 000152  POP_JUMP_FORWARD_IF_TRUE 4 (to 162)
    # 000154  RERAISE 2
    # 000156  COPY 3
    # 000158  POP_EXCEPT
    # 000160  RERAISE 1
    # 000162  POP_TOP
    # 000164  POP_EXCEPT
    # 000166  POP_TOP
    # 000168  POP_TOP
    # 000170  LOAD_CONST 0 (None)
    # 000172  RETURN_VALUE
    # exception table: 40 encoded bytes (validated)
    # exception bytes +0: 83 01 41 0a 03 85 0b 11 02 90 01 41 0a 03 91 0f
    # exception bytes +16: 30 05 a0 01 41 0a 03 ae 0f 41 0a 03 c1 0a 04 41
    # exception bytes +32: 0e 07 c1 11 01 41 0e 07
