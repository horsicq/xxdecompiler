# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # protected branch duplicates an unprotected variable return without continuation provenance
    ...
    # CPython 3.13, first line 3; 100 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 1 (flag)
    # 000006  POP_JUMP_IF_NOT_NONE 10 (to 30)
    # 000010  LOAD_FAST 0 (action)
    # 000012  PUSH_NULL
    # 000014  LOAD_CONST 1 (1)
    # 000016  CALL 1
    # 000024  STORE_FAST 2 (value)
    # 000026  LOAD_FAST 2 (value)
    # 000028  RETURN_VALUE
    # 000030  LOAD_FAST 0 (action)
    # 000032  PUSH_NULL
    # 000034  LOAD_CONST 2 (2)
    # 000036  CALL 1
    # 000044  STORE_FAST 2 (value)
    # 000046  NOP
    # 000048  LOAD_FAST 2 (value)
    # 000050  RETURN_VALUE
    # 000052  PUSH_EXC_INFO
    # 000054  LOAD_GLOBAL 0 (LookupError)
    # 000064  CHECK_EXC_MATCH
    # 000066  POP_JUMP_IF_FALSE 11 (to 92)
    # 000070  POP_TOP
    # 000072  LOAD_FAST 0 (action)
    # 000074  PUSH_NULL
    # 000076  LOAD_CONST 3 (3)
    # 000078  CALL 1
    # 000086  SWAP 2
    # 000088  POP_EXCEPT
    # 000090  RETURN_VALUE
    # 000092  RERAISE 0
    # 000094  COPY 3
    # 000096  POP_EXCEPT
    # 000098  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 0b 1a 00 8f 08 1a 00 9a 12 2f 03 ae 01 2f 03
