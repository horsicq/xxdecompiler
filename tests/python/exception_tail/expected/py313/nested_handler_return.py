# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, left, right, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # handler has cloned effectful continuations requiring exit provenance
    ...
    # CPython 3.13, first line 3; 128 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (action)
    # 000006  PUSH_NULL
    # 000008  LOAD_CONST 1 (1)
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  LOAD_FAST 3 (value)
    # 000022  RETURN_VALUE
    # 000024  PUSH_EXC_INFO
    # 000026  LOAD_GLOBAL 0 (LookupError)
    # 000036  CHECK_EXC_MATCH
    # 000038  POP_JUMP_IF_FALSE 39 (to 120)
    # 000042  POP_TOP
    # 000044  LOAD_FAST 1 (left)
    # 000046  TO_BOOL
    # 000054  POP_JUMP_IF_FALSE 20 (to 98)
    # 000058  LOAD_FAST 2 (right)
    # 000060  TO_BOOL
    # 000068  POP_JUMP_IF_FALSE 2 (to 76)
    # 000072  POP_EXCEPT
    # 000074  RETURN_CONST 0 (None)
    # 000076  LOAD_FAST 0 (action)
    # 000078  PUSH_NULL
    # 000080  LOAD_CONST 2 (2)
    # 000082  CALL 1
    # 000090  STORE_FAST 3 (value)
    # 000092  POP_EXCEPT
    # 000094  LOAD_FAST 3 (value)
    # 000096  RETURN_VALUE
    # 000098  LOAD_FAST 0 (action)
    # 000100  PUSH_NULL
    # 000102  LOAD_CONST 3 (3)
    # 000104  CALL 1
    # 000112  STORE_FAST 3 (value)
    # 000114  POP_EXCEPT
    # 000116  LOAD_FAST 3 (value)
    # 000118  RETURN_VALUE
    # 000120  RERAISE 0
    # 000122  COPY 3
    # 000124  POP_EXCEPT
    # 000126  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 08 0c 00 8c 18 3d 03 a6 08 3d 03 b1 08 3d 03
    # exception bytes +16: bc 01 3d 03
