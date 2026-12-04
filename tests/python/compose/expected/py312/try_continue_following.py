# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(values):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 5; 98 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (values)
    # 000004  GET_ITER
    # 000006  FOR_ITER 14 (to 38)
    # 000010  STORE_FAST 1 (value)
    # 000012  NOP
    # 000014  LOAD_GLOBAL 1 (NULL + record)
    # 000024  LOAD_FAST 1 (value)
    # 000026  CALL 1
    # 000034  POP_TOP
    # 000036  JUMP_BACKWARD 16 (to 6)
    # 000038  END_FOR
    # 000040  LOAD_FAST 0 (values)
    # 000042  RETURN_VALUE
    # 000044  PUSH_EXC_INFO
    # 000046  LOAD_GLOBAL 2 (ValueError)
    # 000056  CHECK_EXC_MATCH
    # 000058  POP_JUMP_IF_FALSE 3 (to 66)
    # 000060  POP_TOP
    # 000062  POP_EXCEPT
    # 000064  JUMP_FORWARD 4 (to 74)
    # 000066  RERAISE 0
    # 000068  COPY 3
    # 000070  POP_EXCEPT
    # 000072  RERAISE 1
    # 000074  LOAD_GLOBAL 5 (NULL + recover)
    # 000084  LOAD_FAST 1 (value)
    # 000086  CALL 1
    # 000094  POP_TOP
    # 000096  JUMP_BACKWARD 46 (to 6)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 0b 16 02 96 09 22 05 a1 01 22 05
