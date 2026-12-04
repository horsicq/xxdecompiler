# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(items, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.12, first line 3; 132 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 39 (to 88)
    # 000010  STORE_FAST 2 (item)
    # 000012  NOP
    # 000014  LOAD_GLOBAL 1 (NULL + action)
    # 000024  LOAD_FAST 2 (item)
    # 000026  CALL 1
    # 000034  POP_TOP
    # 000036  LOAD_FAST 1 (flag)
    # 000038  POP_JUMP_IF_FALSE 12 (to 64)
    # 000040  LOAD_GLOBAL 3 (NULL + cleanup)
    # 000050  LOAD_FAST 2 (item)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  NOP
    # 000064  LOAD_GLOBAL 5 (NULL + following)
    # 000074  LOAD_FAST 2 (item)
    # 000076  CALL 1
    # 000084  POP_TOP
    # 000086  JUMP_BACKWARD 41 (to 6)
    # 000088  END_FOR
    # 000090  LOAD_FAST 1 (flag)
    # 000092  RETURN_VALUE
    # 000094  PUSH_EXC_INFO
    # 000096  LOAD_FAST 1 (flag)
    # 000098  POP_JUMP_IF_FALSE 12 (to 124)
    # 000100  LOAD_GLOBAL 3 (NULL + cleanup)
    # 000110  LOAD_FAST 2 (item)
    # 000112  CALL 1
    # 000120  POP_TOP
    # 000122  RERAISE 0
    # 000124  RERAISE 0
    # 000126  COPY 3
    # 000128  POP_EXCEPT
    # 000130  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 0b 2f 02 af 10 3f 05
