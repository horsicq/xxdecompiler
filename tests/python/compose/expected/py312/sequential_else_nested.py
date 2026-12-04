# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # reachable instruction has no source or machinery claim
    ...
    # CPython 3.12, first line 5; 144 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_GLOBAL 1 (NULL + read)
    # 000014  LOAD_FAST 0 (value)
    # 000016  CALL 1
    # 000024  STORE_FAST 1 (mode)
    # 000026  LOAD_GLOBAL 3 (NULL + prepare)
    # 000036  LOAD_FAST 0 (value)
    # 000038  CALL 1
    # 000046  POP_TOP
    # 000048  NOP
    # 000050  LOAD_GLOBAL 5 (NULL + commit)
    # 000060  LOAD_FAST 0 (value)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  LOAD_FAST 1 (mode)
    # 000074  RETURN_VALUE
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 6 (KeyError)
    # 000088  CHECK_EXC_MATCH
    # 000090  POP_JUMP_IF_FALSE 4 (to 100)
    # 000092  POP_TOP
    # 000094  POP_EXCEPT
    # 000096  LOAD_FAST 1 (mode)
    # 000098  RETURN_VALUE
    # 000100  RERAISE 0
    # 000102  COPY 3
    # 000104  POP_EXCEPT
    # 000106  RERAISE 1
    # 000108  PUSH_EXC_INFO
    # 000110  LOAD_GLOBAL 8 (ValueError)
    # 000120  CHECK_EXC_MATCH
    # 000122  POP_JUMP_IF_FALSE 6 (to 136)
    # 000124  POP_TOP
    # 000126  LOAD_CONST 1 (0)
    # 000128  STORE_FAST 1 (mode)
    # 000130  POP_EXCEPT
    # 000132  LOAD_FAST 1 (mode)
    # 000134  RETURN_VALUE
    # 000136  RERAISE 0
    # 000138  COPY 3
    # 000140  POP_EXCEPT
    # 000142  RERAISE 1
    # exception table: 27 encoded bytes (validated)
    # exception bytes +0: 82 0b 36 00 99 0b 26 00 a6 09 33 03 b2 01 33 03
    # exception bytes +16: b6 0b 41 05 03 c1 04 01 41 05 03
