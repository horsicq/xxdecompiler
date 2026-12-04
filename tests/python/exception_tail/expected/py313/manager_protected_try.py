# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, manager):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 3; 140 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 1 (manager)
    # 000006  BEFORE_WITH
    # 000008  POP_TOP
    # 000010  LOAD_FAST 0 (action)
    # 000012  PUSH_NULL
    # 000014  LOAD_CONST 1 (1)
    # 000016  CALL 1
    # 000024  POP_TOP
    # 000026  LOAD_CONST 0 (None)
    # 000028  LOAD_CONST 0 (None)
    # 000030  LOAD_CONST 0 (None)
    # 000032  CALL 2
    # 000040  POP_TOP
    # 000042  LOAD_FAST 0 (action)
    # 000044  PUSH_NULL
    # 000046  LOAD_CONST 3 (3)
    # 000048  CALL 1
    # 000056  RETURN_VALUE
    # 000058  PUSH_EXC_INFO
    # 000060  WITH_EXCEPT_START
    # 000062  TO_BOOL
    # 000070  POP_JUMP_IF_TRUE 1 (to 76)
    # 000074  RERAISE 2
    # 000076  POP_TOP
    # 000078  POP_EXCEPT
    # 000080  POP_TOP
    # 000082  POP_TOP
    # 000084  JUMP_BACKWARD_NO_INTERRUPT 22 (to 42)
    # 000086  COPY 3
    # 000088  POP_EXCEPT
    # 000090  RERAISE 1
    # 000092  PUSH_EXC_INFO
    # 000094  LOAD_GLOBAL 0 (OSError)
    # 000104  CHECK_EXC_MATCH
    # 000106  POP_JUMP_IF_FALSE 11 (to 132)
    # 000110  POP_TOP
    # 000112  LOAD_FAST 0 (action)
    # 000114  PUSH_NULL
    # 000116  LOAD_CONST 2 (2)
    # 000118  CALL 1
    # 000126  POP_TOP
    # 000128  POP_EXCEPT
    # 000130  JUMP_BACKWARD_NO_INTERRUPT 45 (to 42)
    # 000132  RERAISE 0
    # 000134  COPY 3
    # 000136  POP_EXCEPT
    # 000138  RERAISE 1
    # exception table: 35 encoded bytes (validated)
    # exception bytes +0: 82 02 2e 00 84 09 1d 03 8d 08 2e 00 9d 0a 2b 07
    # exception bytes +16: a7 03 2e 00 ab 03 2e 00 ae 12 41 03 03 c1 02 01
    # exception bytes +32: 41 03 03
