# INCOMPLETE Python module; marked fallback bodies are not recovered source
def acquire(first, second, third, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.12, first line 5; 186 code bytes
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
    # 000082  POP_JUMP_IF_TRUE 1 (to 86)
    # 000084  RERAISE 2
    # 000086  POP_TOP
    # 000088  POP_EXCEPT
    # 000090  POP_TOP
    # 000092  POP_TOP
    # 000094  JUMP_FORWARD 3 (to 102)
    # 000096  COPY 3
    # 000098  POP_EXCEPT
    # 000100  RERAISE 1
    # 000102  LOAD_CONST 0 (None)
    # 000104  LOAD_CONST 0 (None)
    # 000106  LOAD_CONST 0 (None)
    # 000108  CALL 2
    # 000116  POP_TOP
    # 000118  JUMP_FORWARD 12 (to 144)
    # 000120  PUSH_EXC_INFO
    # 000122  WITH_EXCEPT_START
    # 000124  POP_JUMP_IF_TRUE 1 (to 128)
    # 000126  RERAISE 2
    # 000128  POP_TOP
    # 000130  POP_EXCEPT
    # 000132  POP_TOP
    # 000134  POP_TOP
    # 000136  JUMP_FORWARD 3 (to 144)
    # 000138  COPY 3
    # 000140  POP_EXCEPT
    # 000142  RERAISE 1
    # 000144  LOAD_CONST 0 (None)
    # 000146  LOAD_CONST 0 (None)
    # 000148  LOAD_CONST 0 (None)
    # 000150  CALL 2
    # 000158  POP_TOP
    # 000160  RETURN_CONST 0 (None)
    # 000162  PUSH_EXC_INFO
    # 000164  WITH_EXCEPT_START
    # 000166  POP_JUMP_IF_TRUE 1 (to 170)
    # 000168  RERAISE 2
    # 000170  POP_TOP
    # 000172  POP_EXCEPT
    # 000174  POP_TOP
    # 000176  POP_TOP
    # 000178  RETURN_CONST 0 (None)
    # 000180  COPY 3
    # 000182  POP_EXCEPT
    # 000184  RERAISE 1
    # exception table: 52 encoded bytes (validated)
    # exception bytes +0: 83 03 41 11 03 86 03 3c 05 89 02 27 07 8b 09 3c
    # exception bytes +16: 05 94 09 41 11 03 a7 05 30 0b ac 07 3c 05 b3 09
    # exception bytes +32: 41 11 03 bc 05 41 05 09 c1 01 07 41 11 03 c1 11
    # exception bytes +48: 05 41 1a 07
