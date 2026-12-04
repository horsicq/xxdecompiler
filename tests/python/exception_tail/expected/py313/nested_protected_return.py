# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, left, right):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # protected branch duplicates an unprotected variable return without continuation provenance
    ...
    # CPython 3.13, first line 3; 128 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 1 (left)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 28 (to 74)
    # 000018  LOAD_FAST 2 (right)
    # 000020  TO_BOOL
    # 000028  POP_JUMP_IF_FALSE 10 (to 52)
    # 000032  LOAD_FAST 0 (action)
    # 000034  PUSH_NULL
    # 000036  LOAD_CONST 1 (1)
    # 000038  CALL 1
    # 000046  STORE_FAST 3 (value)
    # 000048  LOAD_FAST 3 (value)
    # 000050  RETURN_VALUE
    # 000052  LOAD_FAST 0 (action)
    # 000054  PUSH_NULL
    # 000056  LOAD_CONST 2 (2)
    # 000058  CALL 1
    # 000066  STORE_FAST 3 (value)
    # 000068  NOP
    # 000070  LOAD_FAST 3 (value)
    # 000072  RETURN_VALUE
    # 000074  LOAD_FAST 0 (action)
    # 000076  PUSH_NULL
    # 000078  LOAD_CONST 3 (3)
    # 000080  CALL 1
    # 000088  STORE_FAST 3 (value)
    # 000090  NOP
    # 000092  LOAD_FAST 3 (value)
    # 000094  RETURN_VALUE
    # 000096  PUSH_EXC_INFO
    # 000098  LOAD_GLOBAL 0 (LookupError)
    # 000108  CHECK_EXC_MATCH
    # 000110  POP_JUMP_IF_FALSE 3 (to 120)
    # 000114  POP_TOP
    # 000116  POP_EXCEPT
    # 000118  RETURN_CONST 0 (None)
    # 000120  RERAISE 0
    # 000122  COPY 3
    # 000124  POP_EXCEPT
    # 000126  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 16 30 00 9a 08 30 00 a5 08 30 00 b0 0a 3d 03
    # exception bytes +16: bc 01 3d 03
