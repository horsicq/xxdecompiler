# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.11, first line 5; 170 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_GLOBAL 1 (NULL + read)
    # 000016  LOAD_FAST 0 (value)
    # 000018  PRECALL 1
    # 000022  CALL 1
    # 000032  STORE_FAST 1 (mode)
    # 000034  LOAD_GLOBAL 3 (NULL + prepare)
    # 000046  LOAD_FAST 0 (value)
    # 000048  PRECALL 1
    # 000052  CALL 1
    # 000062  POP_TOP
    # 000064  NOP
    # 000066  LOAD_GLOBAL 5 (NULL + commit)
    # 000078  LOAD_FAST 0 (value)
    # 000080  PRECALL 1
    # 000084  CALL 1
    # 000094  POP_TOP
    # 000096  JUMP_FORWARD 34 (to 166)
    # 000098  PUSH_EXC_INFO
    # 000100  LOAD_GLOBAL 6 (KeyError)
    # 000112  CHECK_EXC_MATCH
    # 000114  POP_JUMP_FORWARD_IF_FALSE 3 (to 122)
    # 000116  POP_TOP
    # 000118  POP_EXCEPT
    # 000120  JUMP_FORWARD 22 (to 166)
    # 000122  RERAISE 0
    # 000124  COPY 3
    # 000126  POP_EXCEPT
    # 000128  RERAISE 1
    # 000130  PUSH_EXC_INFO
    # 000132  LOAD_GLOBAL 8 (ValueError)
    # 000144  CHECK_EXC_MATCH
    # 000146  POP_JUMP_FORWARD_IF_FALSE 5 (to 158)
    # 000148  POP_TOP
    # 000150  LOAD_CONST 1 (0)
    # 000152  STORE_FAST 1 (mode)
    # 000154  POP_EXCEPT
    # 000156  JUMP_FORWARD 4 (to 166)
    # 000158  RERAISE 0
    # 000160  COPY 3
    # 000162  POP_EXCEPT
    # 000164  RERAISE 1
    # 000166  LOAD_FAST 1 (mode)
    # 000168  RETURN_VALUE
    # exception table: 29 encoded bytes (validated)
    # exception bytes +0: 82 0f 41 01 00 a1 0f 31 00 b1 0a 3e 03 bd 01 3e
    # exception bytes +16: 03 c1 01 0c 41 10 03 c1 0f 01 41 10 03
