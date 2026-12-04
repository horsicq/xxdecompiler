# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit():
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.13, first line 5; 132 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 0 (enabled)
    # 000012  TO_BOOL
    # 000020  POP_JUMP_IF_FALSE 17 (to 58)
    # 000024  NOP
    # 000026  LOAD_GLOBAL 3 (prepare + NULL)
    # 000036  CALL 0
    # 000044  POP_TOP
    # 000046  LOAD_GLOBAL 8 (marker)
    # 000056  RETURN_VALUE
    # 000058  LOAD_GLOBAL 7 (finish + NULL)
    # 000068  CALL 0
    # 000076  POP_TOP
    # 000078  LOAD_GLOBAL 8 (marker)
    # 000088  RETURN_VALUE
    # 000090  PUSH_EXC_INFO
    # 000092  LOAD_GLOBAL 4 (ValueError)
    # 000102  CHECK_EXC_MATCH
    # 000104  POP_JUMP_IF_FALSE 8 (to 124)
    # 000108  POP_TOP
    # 000110  POP_EXCEPT
    # 000112  LOAD_GLOBAL 8 (marker)
    # 000122  RETURN_VALUE
    # 000124  RERAISE 0
    # 000126  COPY 3
    # 000128  POP_EXCEPT
    # 000130  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 8d 0a 2d 00 ad 0a 3f 03 be 01 3f 03
