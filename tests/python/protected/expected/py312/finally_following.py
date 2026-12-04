# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.12, first line 3; 128 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_GLOBAL 1 (NULL + action)
    # 000014  CALL 0
    # 000022  POP_TOP
    # 000024  LOAD_FAST 0 (flag)
    # 000026  POP_JUMP_IF_FALSE 21 (to 70)
    # 000028  LOAD_GLOBAL 3 (NULL + cleanup)
    # 000038  CALL 0
    # 000046  POP_TOP
    # 000048  LOAD_GLOBAL 5 (NULL + following)
    # 000058  CALL 0
    # 000066  POP_TOP
    # 000068  RETURN_CONST 0 (None)
    # 000070  LOAD_GLOBAL 5 (NULL + following)
    # 000080  CALL 0
    # 000088  POP_TOP
    # 000090  RETURN_CONST 0 (None)
    # 000092  PUSH_EXC_INFO
    # 000094  LOAD_FAST 0 (flag)
    # 000096  POP_JUMP_IF_FALSE 11 (to 120)
    # 000098  LOAD_GLOBAL 3 (NULL + cleanup)
    # 000108  CALL 0
    # 000116  POP_TOP
    # 000118  RERAISE 0
    # 000120  RERAISE 0
    # 000122  COPY 3
    # 000124  POP_EXCEPT
    # 000126  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 82 0a 2e 00 ae 0f 3d 03
