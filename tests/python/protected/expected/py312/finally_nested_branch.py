# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(outer, inner):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.12, first line 3; 176 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_GLOBAL 1 (NULL + action)
    # 000014  CALL 0
    # 000022  POP_TOP
    # 000024  LOAD_FAST 0 (outer)
    # 000026  POP_JUMP_IF_FALSE 33 (to 94)
    # 000028  LOAD_FAST 1 (inner)
    # 000030  POP_JUMP_IF_FALSE 10 (to 52)
    # 000032  LOAD_GLOBAL 3 (NULL + first)
    # 000042  CALL 0
    # 000050  POP_TOP
    # 000052  LOAD_GLOBAL 5 (NULL + second)
    # 000062  CALL 0
    # 000070  POP_TOP
    # 000072  LOAD_GLOBAL 7 (NULL + following)
    # 000082  CALL 0
    # 000090  POP_TOP
    # 000092  RETURN_CONST 0 (None)
    # 000094  LOAD_GLOBAL 7 (NULL + following)
    # 000104  CALL 0
    # 000112  POP_TOP
    # 000114  RETURN_CONST 0 (None)
    # 000116  PUSH_EXC_INFO
    # 000118  LOAD_FAST 0 (outer)
    # 000120  POP_JUMP_IF_FALSE 23 (to 168)
    # 000122  LOAD_FAST 1 (inner)
    # 000124  POP_JUMP_IF_FALSE 10 (to 146)
    # 000126  LOAD_GLOBAL 3 (NULL + first)
    # 000136  CALL 0
    # 000144  POP_TOP
    # 000146  LOAD_GLOBAL 5 (NULL + second)
    # 000156  CALL 0
    # 000164  POP_TOP
    # 000166  RERAISE 0
    # 000168  RERAISE 0
    # 000170  COPY 3
    # 000172  POP_EXCEPT
    # 000174  RERAISE 1
    # exception table: 9 encoded bytes (validated)
    # exception bytes +0: 82 0a 3a 00 ba 1b 41 15 03
