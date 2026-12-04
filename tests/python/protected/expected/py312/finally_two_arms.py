# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.12, first line 3; 168 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_GLOBAL 1 (NULL + action)
    # 000014  CALL 0
    # 000022  POP_TOP
    # 000024  LOAD_FAST 0 (flag)
    # 000026  POP_JUMP_IF_FALSE 21 (to 70)
    # 000028  LOAD_GLOBAL 3 (NULL + first)
    # 000038  CALL 0
    # 000046  POP_TOP
    # 000048  LOAD_GLOBAL 7 (NULL + following)
    # 000058  CALL 0
    # 000066  POP_TOP
    # 000068  RETURN_CONST 0 (None)
    # 000070  LOAD_GLOBAL 5 (NULL + second)
    # 000080  CALL 0
    # 000088  POP_TOP
    # 000090  LOAD_GLOBAL 7 (NULL + following)
    # 000100  CALL 0
    # 000108  POP_TOP
    # 000110  RETURN_CONST 0 (None)
    # 000112  PUSH_EXC_INFO
    # 000114  LOAD_FAST 0 (flag)
    # 000116  POP_JUMP_IF_FALSE 11 (to 140)
    # 000118  LOAD_GLOBAL 3 (NULL + first)
    # 000128  CALL 0
    # 000136  POP_TOP
    # 000138  RERAISE 0
    # 000140  LOAD_GLOBAL 5 (NULL + second)
    # 000150  CALL 0
    # 000158  POP_TOP
    # 000160  RERAISE 0
    # 000162  COPY 3
    # 000164  POP_EXCEPT
    # 000166  RERAISE 1
    # exception table: 9 encoded bytes (validated)
    # exception bytes +0: 82 0a 38 00 b8 19 41 11 03
