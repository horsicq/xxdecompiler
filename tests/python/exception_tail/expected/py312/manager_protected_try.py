# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, manager):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 3; 128 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 1 (manager)
    # 000006  BEFORE_WITH
    # 000008  POP_TOP
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 0 (action)
    # 000014  LOAD_CONST 1 (1)
    # 000016  CALL 1
    # 000024  POP_TOP
    # 000026  LOAD_CONST 0 (None)
    # 000028  LOAD_CONST 0 (None)
    # 000030  LOAD_CONST 0 (None)
    # 000032  CALL 2
    # 000040  POP_TOP
    # 000042  PUSH_NULL
    # 000044  LOAD_FAST 0 (action)
    # 000046  LOAD_CONST 3 (3)
    # 000048  CALL 1
    # 000056  RETURN_VALUE
    # 000058  PUSH_EXC_INFO
    # 000060  WITH_EXCEPT_START
    # 000062  POP_JUMP_IF_TRUE 1 (to 66)
    # 000064  RERAISE 2
    # 000066  POP_TOP
    # 000068  POP_EXCEPT
    # 000070  POP_TOP
    # 000072  POP_TOP
    # 000074  JUMP_BACKWARD 17 (to 42)
    # 000076  COPY 3
    # 000078  POP_EXCEPT
    # 000080  RERAISE 1
    # 000082  PUSH_EXC_INFO
    # 000084  LOAD_GLOBAL 0 (OSError)
    # 000094  CHECK_EXC_MATCH
    # 000096  POP_JUMP_IF_FALSE 11 (to 120)
    # 000098  POP_TOP
    # 000100  PUSH_NULL
    # 000102  LOAD_FAST 0 (action)
    # 000104  LOAD_CONST 2 (2)
    # 000106  CALL 1
    # 000114  POP_TOP
    # 000116  POP_EXCEPT
    # 000118  JUMP_BACKWARD 39 (to 42)
    # 000120  RERAISE 0
    # 000122  COPY 3
    # 000124  POP_EXCEPT
    # 000126  RERAISE 1
    # exception table: 28 encoded bytes (validated)
    # exception bytes +0: 82 02 29 00 84 09 1d 03 8d 08 29 00 9d 05 26 07
    # exception bytes +16: a2 07 29 00 a9 11 3d 03 bc 01 3d 03
