# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # handler has cloned effectful continuations requiring exit provenance
    ...
    # CPython 3.12, first line 5; 130 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_GLOBAL 1 (NULL + use)
    # 000014  LOAD_FAST 0 (value)
    # 000016  CALL 1
    # 000024  POP_TOP
    # 000026  LOAD_FAST 0 (value)
    # 000028  RETURN_VALUE
    # 000030  PUSH_EXC_INFO
    # 000032  LOAD_GLOBAL 2 (ValueError)
    # 000042  CHECK_EXC_MATCH
    # 000044  POP_JUMP_IF_FALSE 38 (to 122)
    # 000046  POP_TOP
    # 000048  LOAD_FAST 0 (value)
    # 000050  POP_JUMP_IF_FALSE 32 (to 116)
    # 000052  NOP
    # 000054  LOAD_GLOBAL 5 (NULL + repair)
    # 000064  LOAD_FAST 0 (value)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  POP_EXCEPT
    # 000078  LOAD_FAST 0 (value)
    # 000080  RETURN_VALUE
    # 000082  PUSH_EXC_INFO
    # 000084  LOAD_GLOBAL 6 (KeyError)
    # 000094  CHECK_EXC_MATCH
    # 000096  POP_JUMP_IF_FALSE 5 (to 108)
    # 000098  POP_TOP
    # 000100  POP_EXCEPT
    # 000102  POP_EXCEPT
    # 000104  LOAD_FAST 0 (value)
    # 000106  RETURN_VALUE
    # 000108  RERAISE 0
    # 000110  COPY 3
    # 000112  POP_EXCEPT
    # 000114  RERAISE 1
    # 000116  POP_EXCEPT
    # 000118  LOAD_FAST 0 (value)
    # 000120  RETURN_VALUE
    # 000122  RERAISE 0
    # 000124  COPY 3
    # 000126  POP_EXCEPT
    # 000128  RERAISE 1
    # exception table: 32 encoded bytes (validated)
    # exception bytes +0: 82 0b 0f 00 8f 0b 3e 03 9b 0b 29 02 a9 09 37 05
    # exception bytes +16: b2 01 3e 03 b6 01 37 05 b7 03 3e 03 bd 01 3e 03
