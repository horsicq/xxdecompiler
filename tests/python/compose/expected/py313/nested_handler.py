# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # handler has cloned effectful continuations requiring exit provenance
    ...
    # CPython 3.13, first line 5; 144 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_GLOBAL 1 (use + NULL)
    # 000014  LOAD_FAST 0 (value)
    # 000016  CALL 1
    # 000024  POP_TOP
    # 000026  LOAD_FAST 0 (value)
    # 000028  RETURN_VALUE
    # 000030  PUSH_EXC_INFO
    # 000032  LOAD_GLOBAL 2 (ValueError)
    # 000042  CHECK_EXC_MATCH
    # 000044  POP_JUMP_IF_FALSE 44 (to 136)
    # 000048  POP_TOP
    # 000050  LOAD_FAST 0 (value)
    # 000052  TO_BOOL
    # 000060  POP_JUMP_IF_FALSE 33 (to 130)
    # 000064  NOP
    # 000066  LOAD_GLOBAL 5 (repair + NULL)
    # 000076  LOAD_FAST 0 (value)
    # 000078  CALL 1
    # 000086  POP_TOP
    # 000088  POP_EXCEPT
    # 000090  LOAD_FAST 0 (value)
    # 000092  RETURN_VALUE
    # 000094  PUSH_EXC_INFO
    # 000096  LOAD_GLOBAL 6 (KeyError)
    # 000106  CHECK_EXC_MATCH
    # 000108  POP_JUMP_IF_FALSE 5 (to 122)
    # 000112  POP_TOP
    # 000114  POP_EXCEPT
    # 000116  POP_EXCEPT
    # 000118  LOAD_FAST 0 (value)
    # 000120  RETURN_VALUE
    # 000122  RERAISE 0
    # 000124  COPY 3
    # 000126  POP_EXCEPT
    # 000128  RERAISE 1
    # 000130  POP_EXCEPT
    # 000132  LOAD_FAST 0 (value)
    # 000134  RETURN_VALUE
    # 000136  RERAISE 0
    # 000138  COPY 3
    # 000140  POP_EXCEPT
    # 000142  RERAISE 1
    # exception table: 37 encoded bytes (validated)
    # exception bytes +0: 82 0b 0f 00 8f 11 41 05 03 a1 0b 2f 02 af 0a 3e
    # exception bytes +16: 05 b9 01 41 05 03 bd 01 3e 05 be 03 41 05 03 c1
    # exception bytes +32: 04 01 41 05 03
