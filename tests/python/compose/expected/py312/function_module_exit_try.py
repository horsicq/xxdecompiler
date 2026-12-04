# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit():
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.12, first line 5; 120 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 0 (enabled)
    # 000012  POP_JUMP_IF_FALSE 17 (to 48)
    # 000014  NOP
    # 000016  LOAD_GLOBAL 3 (NULL + prepare)
    # 000026  CALL 0
    # 000034  POP_TOP
    # 000036  LOAD_GLOBAL 8 (marker)
    # 000046  RETURN_VALUE
    # 000048  LOAD_GLOBAL 7 (NULL + finish)
    # 000058  CALL 0
    # 000066  POP_TOP
    # 000068  LOAD_GLOBAL 8 (marker)
    # 000078  RETURN_VALUE
    # 000080  PUSH_EXC_INFO
    # 000082  LOAD_GLOBAL 4 (ValueError)
    # 000092  CHECK_EXC_MATCH
    # 000094  POP_JUMP_IF_FALSE 8 (to 112)
    # 000096  POP_TOP
    # 000098  POP_EXCEPT
    # 000100  LOAD_GLOBAL 8 (marker)
    # 000110  RETURN_VALUE
    # 000112  RERAISE 0
    # 000114  COPY 3
    # 000116  POP_EXCEPT
    # 000118  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 88 0a 28 00 a8 09 39 03 b8 01 39 03
