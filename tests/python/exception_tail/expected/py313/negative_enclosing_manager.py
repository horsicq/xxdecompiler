# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, manager, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # bare handler crosses an unproven pending cleanup state
    ...
    # CPython 3.13, first line 3; 160 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (manager)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  NOP
    # 000010  LOAD_FAST 0 (action)
    # 000012  PUSH_NULL
    # 000014  LOAD_CONST 1 (1)
    # 000016  CALL 1
    # 000024  POP_TOP
    # 000026  LOAD_FAST 0 (action)
    # 000028  PUSH_NULL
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
    # 000066  TO_BOOL
    # 000074  POP_JUMP_IF_FALSE 19 (to 116)
    # 000078  LOAD_FAST 0 (action)
    # 000080  PUSH_NULL
    # 000082  LOAD_CONST 2 (2)
    # 000084  CALL 1
    # 000092  SWAP 2
    # 000094  POP_EXCEPT
    # 000096  SWAP 2
    # 000098  LOAD_CONST 0 (None)
    # 000100  LOAD_CONST 0 (None)
    # 000102  LOAD_CONST 0 (None)
    # 000104  CALL 2
    # 000112  POP_TOP
    # 000114  RETURN_VALUE
    # 000116  POP_EXCEPT
    # 000118  JUMP_BACKWARD_NO_INTERRUPT 47 (to 26)
    # 000120  COPY 3
    # 000122  POP_EXCEPT
    # 000124  RERAISE 1
    # 000126  PUSH_EXC_INFO
    # 000128  WITH_EXCEPT_START
    # 000130  TO_BOOL
    # 000138  POP_JUMP_IF_TRUE 1 (to 144)
    # 000142  RERAISE 2
    # 000144  POP_TOP
    # 000146  POP_EXCEPT
    # 000148  POP_TOP
    # 000150  POP_TOP
    # 000152  RETURN_CONST 0 (None)
    # 000154  COPY 3
    # 000156  POP_EXCEPT
    # 000158  RERAISE 1
    # exception table: 29 encoded bytes (validated)
    # exception bytes +0: 83 01 3f 03 85 08 1e 02 8d 07 3f 03 9e 11 3c 05
    # exception bytes +16: af 01 3f 03 ba 05 3f 03 bf 0a 41 0d 07
