# INCOMPLETE Python module; marked fallback bodies are not recovered source
def acquire(first, second, third, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.13, first line 5; 216 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (first)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  LOAD_FAST 1 (second)
    # 000010  BEFORE_WITH
    # 000012  POP_TOP
    # 000014  LOAD_FAST 2 (third)
    # 000016  BEFORE_WITH
    # 000018  POP_TOP
    # 000020  LOAD_FAST 3 (value)
    # 000022  SWAP 2
    # 000024  LOAD_CONST 0 (None)
    # 000026  LOAD_CONST 0 (None)
    # 000028  LOAD_CONST 0 (None)
    # 000030  CALL 2
    # 000038  POP_TOP
    # 000040  SWAP 2
    # 000042  LOAD_CONST 0 (None)
    # 000044  LOAD_CONST 0 (None)
    # 000046  LOAD_CONST 0 (None)
    # 000048  CALL 2
    # 000056  POP_TOP
    # 000058  SWAP 2
    # 000060  LOAD_CONST 0 (None)
    # 000062  LOAD_CONST 0 (None)
    # 000064  LOAD_CONST 0 (None)
    # 000066  CALL 2
    # 000074  POP_TOP
    # 000076  RETURN_VALUE
    # 000078  PUSH_EXC_INFO
    # 000080  WITH_EXCEPT_START
    # 000082  TO_BOOL
    # 000090  POP_JUMP_IF_TRUE 1 (to 96)
    # 000094  RERAISE 2
    # 000096  POP_TOP
    # 000098  POP_EXCEPT
    # 000100  POP_TOP
    # 000102  POP_TOP
    # 000104  JUMP_FORWARD 3 (to 112)
    # 000106  COPY 3
    # 000108  POP_EXCEPT
    # 000110  RERAISE 1
    # 000112  LOAD_CONST 0 (None)
    # 000114  LOAD_CONST 0 (None)
    # 000116  LOAD_CONST 0 (None)
    # 000118  CALL 2
    # 000126  POP_TOP
    # 000128  JUMP_FORWARD 17 (to 164)
    # 000130  PUSH_EXC_INFO
    # 000132  WITH_EXCEPT_START
    # 000134  TO_BOOL
    # 000142  POP_JUMP_IF_TRUE 1 (to 148)
    # 000146  RERAISE 2
    # 000148  POP_TOP
    # 000150  POP_EXCEPT
    # 000152  POP_TOP
    # 000154  POP_TOP
    # 000156  JUMP_FORWARD 3 (to 164)
    # 000158  COPY 3
    # 000160  POP_EXCEPT
    # 000162  RERAISE 1
    # 000164  LOAD_CONST 0 (None)
    # 000166  LOAD_CONST 0 (None)
    # 000168  LOAD_CONST 0 (None)
    # 000170  CALL 2
    # 000178  POP_TOP
    # 000180  RETURN_CONST 0 (None)
    # 000182  PUSH_EXC_INFO
    # 000184  WITH_EXCEPT_START
    # 000186  TO_BOOL
    # 000194  POP_JUMP_IF_TRUE 1 (to 200)
    # 000198  RERAISE 2
    # 000200  POP_TOP
    # 000202  POP_EXCEPT
    # 000204  POP_TOP
    # 000206  POP_TOP
    # 000208  RETURN_CONST 0 (None)
    # 000210  COPY 3
    # 000212  POP_EXCEPT
    # 000214  RERAISE 1
    # exception table: 56 encoded bytes (validated)
    # exception bytes +0: 83 03 41 1b 03 86 03 41 01 05 89 02 27 07 8b 09
    # exception bytes +16: 41 01 05 94 09 41 1b 03 a7 0a 35 0b b1 07 41 01
    # exception bytes +32: 05 b8 09 41 1b 03 c1 01 0a 41 0f 09 c1 0b 07 41
    # exception bytes +48: 1b 03 c1 1b 0a 41 29 07
