# INCOMPLETE Python module; marked fallback bodies are not recovered source
def acquire(first, second, third, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.11, first line 5; 216 code bytes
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
    # 000030  PRECALL 2
    # 000034  CALL 2
    # 000044  POP_TOP
    # 000046  SWAP 2
    # 000048  LOAD_CONST 0 (None)
    # 000050  LOAD_CONST 0 (None)
    # 000052  LOAD_CONST 0 (None)
    # 000054  PRECALL 2
    # 000058  CALL 2
    # 000068  POP_TOP
    # 000070  SWAP 2
    # 000072  LOAD_CONST 0 (None)
    # 000074  LOAD_CONST 0 (None)
    # 000076  LOAD_CONST 0 (None)
    # 000078  PRECALL 2
    # 000082  CALL 2
    # 000092  POP_TOP
    # 000094  RETURN_VALUE
    # 000096  PUSH_EXC_INFO
    # 000098  WITH_EXCEPT_START
    # 000100  POP_JUMP_FORWARD_IF_TRUE 4 (to 110)
    # 000102  RERAISE 2
    # 000104  COPY 3
    # 000106  POP_EXCEPT
    # 000108  RERAISE 1
    # 000110  POP_TOP
    # 000112  POP_EXCEPT
    # 000114  POP_TOP
    # 000116  POP_TOP
    # 000118  LOAD_CONST 0 (None)
    # 000120  LOAD_CONST 0 (None)
    # 000122  LOAD_CONST 0 (None)
    # 000124  PRECALL 2
    # 000128  CALL 2
    # 000138  POP_TOP
    # 000140  JUMP_FORWARD 11 (to 164)
    # 000142  PUSH_EXC_INFO
    # 000144  WITH_EXCEPT_START
    # 000146  POP_JUMP_FORWARD_IF_TRUE 4 (to 156)
    # 000148  RERAISE 2
    # 000150  COPY 3
    # 000152  POP_EXCEPT
    # 000154  RERAISE 1
    # 000156  POP_TOP
    # 000158  POP_EXCEPT
    # 000160  POP_TOP
    # 000162  POP_TOP
    # 000164  LOAD_CONST 0 (None)
    # 000166  LOAD_CONST 0 (None)
    # 000168  LOAD_CONST 0 (None)
    # 000170  PRECALL 2
    # 000174  CALL 2
    # 000184  POP_TOP
    # 000186  LOAD_CONST 0 (None)
    # 000188  RETURN_VALUE
    # 000190  PUSH_EXC_INFO
    # 000192  WITH_EXCEPT_START
    # 000194  POP_JUMP_FORWARD_IF_TRUE 4 (to 204)
    # 000196  RERAISE 2
    # 000198  COPY 3
    # 000200  POP_EXCEPT
    # 000202  RERAISE 1
    # 000204  POP_TOP
    # 000206  POP_EXCEPT
    # 000208  POP_TOP
    # 000210  POP_TOP
    # 000212  LOAD_CONST 0 (None)
    # 000214  RETURN_VALUE
    # exception table: 83 encoded bytes (validated)
    # exception bytes +0: 83 03 41 1f 03 86 03 41 07 05 89 02 30 07 8b 0c
    # exception bytes +16: 41 07 05 97 0c 41 1f 03 b0 04 34 0b b4 03 41 07
    # exception bytes +32: 05 b7 01 34 0b b8 03 41 07 05 bb 0c 41 1f 03 c1
    # exception bytes +48: 07 04 41 0b 09 c1 0b 03 41 1f 03 c1 0e 01 41 0b
    # exception bytes +64: 09 c1 0f 03 41 1f 03 c1 1f 04 41 23 07 c1 26 01
    # exception bytes +80: 41 23 07
