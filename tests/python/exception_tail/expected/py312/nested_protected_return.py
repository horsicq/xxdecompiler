# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, left, right):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # protected branch duplicates an unprotected variable return without continuation provenance
    ...
    # CPython 3.12, first line 3; 106 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 1 (left)
    # 000006  POP_JUMP_IF_FALSE 23 (to 54)
    # 000008  LOAD_FAST 2 (right)
    # 000010  POP_JUMP_IF_FALSE 10 (to 32)
    # 000012  PUSH_NULL
    # 000014  LOAD_FAST 0 (action)
    # 000016  LOAD_CONST 1 (1)
    # 000018  CALL 1
    # 000026  STORE_FAST 3 (value)
    # 000028  LOAD_FAST 3 (value)
    # 000030  RETURN_VALUE
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST 0 (action)
    # 000036  LOAD_CONST 2 (2)
    # 000038  CALL 1
    # 000046  STORE_FAST 3 (value)
    # 000048  NOP
    # 000050  LOAD_FAST 3 (value)
    # 000052  RETURN_VALUE
    # 000054  PUSH_NULL
    # 000056  LOAD_FAST 0 (action)
    # 000058  LOAD_CONST 3 (3)
    # 000060  CALL 1
    # 000068  STORE_FAST 3 (value)
    # 000070  NOP
    # 000072  LOAD_FAST 3 (value)
    # 000074  RETURN_VALUE
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 0 (LookupError)
    # 000088  CHECK_EXC_MATCH
    # 000090  POP_JUMP_IF_FALSE 3 (to 98)
    # 000092  POP_TOP
    # 000094  POP_EXCEPT
    # 000096  RETURN_CONST 0 (None)
    # 000098  RERAISE 0
    # 000100  COPY 3
    # 000102  POP_EXCEPT
    # 000104  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 0c 26 00 90 08 26 00 9b 08 26 00 a6 09 32 03
    # exception bytes +16: b1 01 32 03
