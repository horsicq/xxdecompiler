# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, left, right, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # handler has cloned effectful continuations requiring exit provenance
    ...
    # CPython 3.12, first line 3; 106 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  PUSH_NULL
    # 000006  LOAD_FAST 0 (action)
    # 000008  LOAD_CONST 1 (1)
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  LOAD_FAST 3 (value)
    # 000022  RETURN_VALUE
    # 000024  PUSH_EXC_INFO
    # 000026  LOAD_GLOBAL 0 (LookupError)
    # 000036  CHECK_EXC_MATCH
    # 000038  POP_JUMP_IF_FALSE 29 (to 98)
    # 000040  POP_TOP
    # 000042  LOAD_FAST 1 (left)
    # 000044  POP_JUMP_IF_FALSE 15 (to 76)
    # 000046  LOAD_FAST 2 (right)
    # 000048  POP_JUMP_IF_FALSE 2 (to 54)
    # 000050  POP_EXCEPT
    # 000052  RETURN_CONST 0 (None)
    # 000054  PUSH_NULL
    # 000056  LOAD_FAST 0 (action)
    # 000058  LOAD_CONST 2 (2)
    # 000060  CALL 1
    # 000068  STORE_FAST 3 (value)
    # 000070  POP_EXCEPT
    # 000072  LOAD_FAST 3 (value)
    # 000074  RETURN_VALUE
    # 000076  PUSH_NULL
    # 000078  LOAD_FAST 0 (action)
    # 000080  LOAD_CONST 3 (3)
    # 000082  CALL 1
    # 000090  STORE_FAST 3 (value)
    # 000092  POP_EXCEPT
    # 000094  LOAD_FAST 3 (value)
    # 000096  RETURN_VALUE
    # 000098  RERAISE 0
    # 000100  COPY 3
    # 000102  POP_EXCEPT
    # 000104  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 08 0c 00 8c 0d 32 03 9b 08 32 03 a6 08 32 03
    # exception bytes +16: b1 01 32 03
