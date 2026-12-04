# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(values):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 5; 104 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (values)
    # 000004  GET_ITER
    # 000006  FOR_ITER 14 (to 38)
    # 000010  STORE_FAST 1 (value)
    # 000012  NOP
    # 000014  LOAD_GLOBAL 1 (NULL + use)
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
    # 000058  POP_JUMP_IF_FALSE 18 (to 96)
    # 000060  POP_TOP
    # 000062  LOAD_GLOBAL 5 (NULL + stop)
    # 000072  LOAD_FAST 1 (value)
    # 000074  CALL 1
    # 000082  POP_JUMP_IF_FALSE 4 (to 92)
    # 000084  POP_EXCEPT
    # 000086  POP_TOP
    # 000088  LOAD_FAST 0 (values)
    # 000090  RETURN_VALUE
    # 000092  POP_EXCEPT
    # 000094  JUMP_BACKWARD 45 (to 6)
    # 000096  RERAISE 0
    # 000098  COPY 3
    # 000100  POP_EXCEPT
    # 000102  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 0b 16 02 96 14 31 05 b0 01 31 05
