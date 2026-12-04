# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # protected branch duplicates an unprotected variable return without continuation provenance
    ...
    # CPython 3.12, first line 3; 96 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 1 (flag)
    # 000006  POP_JUMP_IF_NOT_NONE 10 (to 28)
    # 000008  PUSH_NULL
    # 000010  LOAD_FAST 0 (action)
    # 000012  LOAD_CONST 1 (1)
    # 000014  CALL 1
    # 000022  STORE_FAST 2 (value)
    # 000024  LOAD_FAST 2 (value)
    # 000026  RETURN_VALUE
    # 000028  PUSH_NULL
    # 000030  LOAD_FAST 0 (action)
    # 000032  LOAD_CONST 2 (2)
    # 000034  CALL 1
    # 000042  STORE_FAST 2 (value)
    # 000044  NOP
    # 000046  LOAD_FAST 2 (value)
    # 000048  RETURN_VALUE
    # 000050  PUSH_EXC_INFO
    # 000052  LOAD_GLOBAL 0 (LookupError)
    # 000062  CHECK_EXC_MATCH
    # 000064  POP_JUMP_IF_FALSE 11 (to 88)
    # 000066  POP_TOP
    # 000068  PUSH_NULL
    # 000070  LOAD_FAST 0 (action)
    # 000072  LOAD_CONST 3 (3)
    # 000074  CALL 1
    # 000082  SWAP 2
    # 000084  POP_EXCEPT
    # 000086  RETURN_VALUE
    # 000088  RERAISE 0
    # 000090  COPY 3
    # 000092  POP_EXCEPT
    # 000094  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 0a 19 00 8e 08 19 00 99 11 2d 03 ac 01 2d 03
