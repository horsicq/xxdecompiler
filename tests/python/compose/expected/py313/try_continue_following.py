# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(values):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 5; 106 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (values)
    # 000004  GET_ITER
    # 000006  FOR_ITER 15 (to 40)
    # 000010  STORE_FAST 1 (value)
    # 000012  NOP
    # 000014  LOAD_GLOBAL 1 (record + NULL)
    # 000024  LOAD_FAST 1 (value)
    # 000026  CALL 1
    # 000034  POP_TOP
    # 000036  JUMP_BACKWARD 17 (to 6)
    # 000040  END_FOR
    # 000042  POP_TOP
    # 000044  LOAD_FAST 0 (values)
    # 000046  RETURN_VALUE
    # 000048  PUSH_EXC_INFO
    # 000050  LOAD_GLOBAL 2 (ValueError)
    # 000060  CHECK_EXC_MATCH
    # 000062  POP_JUMP_IF_FALSE 3 (to 72)
    # 000066  POP_TOP
    # 000068  POP_EXCEPT
    # 000070  JUMP_FORWARD 4 (to 80)
    # 000072  RERAISE 0
    # 000074  COPY 3
    # 000076  POP_EXCEPT
    # 000078  RERAISE 1
    # 000080  LOAD_GLOBAL 5 (recover + NULL)
    # 000090  LOAD_FAST 1 (value)
    # 000092  CALL 1
    # 000100  POP_TOP
    # 000102  JUMP_BACKWARD 50 (to 6)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 0b 18 02 98 0a 25 05 a4 01 25 05
