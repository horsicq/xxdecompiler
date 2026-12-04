# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # bare-handler loop exit scheduling requires provenance
    ...
    # CPython 3.11, first line 3; 136 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (flag)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 63 (to 132)
    # 000006  NOP
    # 000008  NOP
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 0 (action)
    # 000014  PRECALL 0
    # 000018  CALL 0
    # 000028  POP_TOP
    # 000030  JUMP_FORWARD 27 (to 86)
    # 000032  PUSH_EXC_INFO
    # 000034  LOAD_GLOBAL 0 (LookupError)
    # 000046  CHECK_EXC_MATCH
    # 000048  POP_JUMP_FORWARD_IF_FALSE 14 (to 78)
    # 000050  POP_TOP
    # 000052  PUSH_NULL
    # 000054  LOAD_FAST 0 (action)
    # 000056  LOAD_CONST 1 (1)
    # 000058  PRECALL 1
    # 000062  CALL 1
    # 000072  POP_TOP
    # 000074  POP_EXCEPT
    # 000076  JUMP_FORWARD 4 (to 86)
    # 000078  RERAISE 0
    # 000080  COPY 3
    # 000082  POP_EXCEPT
    # 000084  RERAISE 1
    # 000086  JUMP_FORWARD 18 (to 124)
    # 000088  PUSH_EXC_INFO
    # 000090  POP_TOP
    # 000092  PUSH_NULL
    # 000094  LOAD_FAST 0 (action)
    # 000096  LOAD_CONST 2 (2)
    # 000098  PRECALL 1
    # 000102  CALL 1
    # 000112  POP_TOP
    # 000114  POP_EXCEPT
    # 000116  JUMP_FORWARD 3 (to 124)
    # 000118  COPY 3
    # 000120  POP_EXCEPT
    # 000122  RERAISE 1
    # 000124  LOAD_FAST 1 (flag)
    # 000126  POP_JUMP_BACKWARD_IF_TRUE 61 (to 6)
    # 000128  LOAD_CONST 0 (None)
    # 000130  RETURN_VALUE
    # 000132  LOAD_CONST 0 (None)
    # 000134  RETURN_VALUE
    # exception table: 28 encoded bytes (validated)
    # exception bytes +0: 85 0a 10 00 8f 01 2c 00 90 15 28 03 a5 02 2c 00
    # exception bytes +16: a7 01 28 03 a8 03 2c 00 ac 0d 3b 03
