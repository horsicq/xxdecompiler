# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.13, first line 3; 170 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_GLOBAL 1 (action + NULL)
    # 000014  CALL 0
    # 000022  POP_TOP
    # 000024  LOAD_FAST 0 (flag)
    # 000026  TO_BOOL
    # 000034  POP_JUMP_IF_FALSE 11 (to 60)
    # 000038  LOAD_GLOBAL 3 (first + NULL)
    # 000048  CALL 0
    # 000056  POP_TOP
    # 000058  JUMP_FORWARD 11 (to 82)
    # 000060  LOAD_GLOBAL 5 (second + NULL)
    # 000070  CALL 0
    # 000078  POP_TOP
    # 000080  NOP
    # 000082  LOAD_GLOBAL 7 (following + NULL)
    # 000092  CALL 0
    # 000100  POP_TOP
    # 000102  RETURN_CONST 0 (None)
    # 000104  PUSH_EXC_INFO
    # 000106  LOAD_FAST 0 (flag)
    # 000108  TO_BOOL
    # 000116  POP_JUMP_IF_FALSE 11 (to 142)
    # 000120  LOAD_GLOBAL 3 (first + NULL)
    # 000130  CALL 0
    # 000138  POP_TOP
    # 000140  RERAISE 0
    # 000142  LOAD_GLOBAL 5 (second + NULL)
    # 000152  CALL 0
    # 000160  POP_TOP
    # 000162  RERAISE 0
    # 000164  COPY 3
    # 000166  POP_EXCEPT
    # 000168  RERAISE 1
    # exception table: 9 encoded bytes (validated)
    # exception bytes +0: 82 0a 34 00 b4 1e 41 12 03
