# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(items, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.13, first line 3; 214 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 65 (to 140)
    # 000010  STORE_FAST 2 (item)
    # 000012  NOP
    # 000014  LOAD_FAST 1 (flag)
    # 000016  TO_BOOL
    # 000024  POP_JUMP_IF_FALSE 23 (to 74)
    # 000028  NOP
    # 000030  LOAD_FAST 1 (flag)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_FALSE 13 (to 70)
    # 000044  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000054  LOAD_FAST 2 (item)
    # 000056  CALL 1
    # 000064  POP_TOP
    # 000066  POP_TOP
    # 000068  JUMP_FORWARD 37 (to 144)
    # 000070  POP_TOP
    # 000072  JUMP_FORWARD 35 (to 144)
    # 000074  LOAD_GLOBAL 3 (action + NULL)
    # 000084  LOAD_FAST 2 (item)
    # 000086  CALL 1
    # 000094  POP_TOP
    # 000096  LOAD_FAST 1 (flag)
    # 000098  TO_BOOL
    # 000106  POP_JUMP_IF_FALSE 13 (to 136)
    # 000110  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000120  LOAD_FAST 2 (item)
    # 000122  CALL 1
    # 000130  POP_TOP
    # 000132  JUMP_BACKWARD 65 (to 6)
    # 000136  JUMP_BACKWARD 67 (to 6)
    # 000140  END_FOR
    # 000142  POP_TOP
    # 000144  LOAD_GLOBAL 5 (following + NULL)
    # 000154  CALL 0
    # 000162  POP_TOP
    # 000164  RETURN_CONST 0 (None)
    # 000166  PUSH_EXC_INFO
    # 000168  LOAD_FAST 1 (flag)
    # 000170  TO_BOOL
    # 000178  POP_JUMP_IF_FALSE 12 (to 206)
    # 000182  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000192  LOAD_FAST 2 (item)
    # 000194  CALL 1
    # 000202  POP_TOP
    # 000204  RERAISE 0
    # 000206  RERAISE 0
    # 000208  COPY 3
    # 000210  POP_EXCEPT
    # 000212  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 87 07 41 13 02 a5 0b 41 13 02 c1 13 15 41 28 05
