# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.11, first line 3; 200 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_GLOBAL 1 (NULL + action)
    # 000016  PRECALL 0
    # 000020  CALL 0
    # 000030  POP_TOP
    # 000032  LOAD_FAST 0 (flag)
    # 000034  POP_JUMP_FORWARD_IF_FALSE 15 (to 66)
    # 000036  LOAD_GLOBAL 3 (NULL + first)
    # 000048  PRECALL 0
    # 000052  CALL 0
    # 000062  POP_TOP
    # 000064  JUMP_FORWARD 51 (to 168)
    # 000066  LOAD_GLOBAL 5 (NULL + second)
    # 000078  PRECALL 0
    # 000082  CALL 0
    # 000092  POP_TOP
    # 000094  JUMP_FORWARD 36 (to 168)
    # 000096  PUSH_EXC_INFO
    # 000098  LOAD_FAST 0 (flag)
    # 000100  POP_JUMP_FORWARD_IF_FALSE 15 (to 132)
    # 000102  LOAD_GLOBAL 3 (NULL + first)
    # 000114  PRECALL 0
    # 000118  CALL 0
    # 000128  POP_TOP
    # 000130  RERAISE 0
    # 000132  LOAD_GLOBAL 5 (NULL + second)
    # 000144  PRECALL 0
    # 000148  CALL 0
    # 000158  POP_TOP
    # 000160  RERAISE 0
    # 000162  COPY 3
    # 000164  POP_EXCEPT
    # 000166  RERAISE 1
    # 000168  LOAD_GLOBAL 7 (NULL + following)
    # 000180  PRECALL 0
    # 000184  CALL 0
    # 000194  POP_TOP
    # 000196  LOAD_CONST 0 (None)
    # 000198  RETURN_VALUE
    # exception table: 9 encoded bytes (validated)
    # exception bytes +0: 82 0e 30 00 b0 21 41 11 03
