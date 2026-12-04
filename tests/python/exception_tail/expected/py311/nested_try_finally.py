# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.11, first line 3; 198 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  PUSH_NULL
    # 000006  LOAD_FAST 0 (action)
    # 000008  LOAD_CONST 1 (1)
    # 000010  PRECALL 1
    # 000014  CALL 1
    # 000024  POP_TOP
    # 000026  NOP
    # 000028  PUSH_NULL
    # 000030  LOAD_FAST 0 (action)
    # 000032  LOAD_CONST 2 (2)
    # 000034  PRECALL 1
    # 000038  CALL 1
    # 000048  POP_TOP
    # 000050  LOAD_CONST 0 (None)
    # 000052  RETURN_VALUE
    # 000054  PUSH_EXC_INFO
    # 000056  LOAD_GLOBAL 0 (LookupError)
    # 000068  CHECK_EXC_MATCH
    # 000070  POP_JUMP_FORWARD_IF_FALSE 15 (to 102)
    # 000072  POP_TOP
    # 000074  PUSH_NULL
    # 000076  LOAD_FAST 0 (action)
    # 000078  LOAD_CONST 3 (3)
    # 000080  PRECALL 1
    # 000084  CALL 1
    # 000094  POP_TOP
    # 000096  POP_EXCEPT
    # 000098  LOAD_CONST 0 (None)
    # 000100  RETURN_VALUE
    # 000102  RERAISE 0
    # 000104  COPY 3
    # 000106  POP_EXCEPT
    # 000108  RERAISE 1
    # 000110  PUSH_EXC_INFO
    # 000112  NOP
    # 000114  PUSH_NULL
    # 000116  LOAD_FAST 0 (action)
    # 000118  LOAD_CONST 2 (2)
    # 000120  PRECALL 1
    # 000124  CALL 1
    # 000134  POP_TOP
    # 000136  RERAISE 0
    # 000138  PUSH_EXC_INFO
    # 000140  LOAD_GLOBAL 0 (LookupError)
    # 000152  CHECK_EXC_MATCH
    # 000154  POP_JUMP_FORWARD_IF_FALSE 14 (to 184)
    # 000156  POP_TOP
    # 000158  PUSH_NULL
    # 000160  LOAD_FAST 0 (action)
    # 000162  LOAD_CONST 3 (3)
    # 000164  PRECALL 1
    # 000168  CALL 1
    # 000178  POP_TOP
    # 000180  POP_EXCEPT
    # 000182  RERAISE 0
    # 000184  RERAISE 0
    # 000186  COPY 3
    # 000188  POP_EXCEPT
    # 000190  RERAISE 1
    # 000192  COPY 3
    # 000194  POP_EXCEPT
    # 000196  RERAISE 1
    # exception table: 56 encoded bytes (validated)
    # exception bytes +0: 82 0b 37 00 8e 0b 1b 00 9b 15 34 03 b3 01 34 03
    # exception bytes +16: b7 01 41 20 03 b9 0b 41 05 04 c1 04 01 41 20 03
    # exception bytes +32: c1 05 15 41 1d 07 c1 1a 02 41 20 03 c1 1c 01 41
    # exception bytes +48: 1d 07 c1 1d 03 41 20 03
