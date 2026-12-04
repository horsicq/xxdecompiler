# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(items, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.12, first line 3; 164 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 46 (to 102)
    # 000010  STORE_FAST 2 (item)
    # 000012  NOP
    # 000014  LOAD_FAST 1 (flag)
    # 000016  POP_JUMP_IF_FALSE 16 (to 50)
    # 000018  NOP
    # 000020  LOAD_FAST 1 (flag)
    # 000022  POP_JUMP_IF_TRUE 1 (to 26)
    # 000024  JUMP_BACKWARD 10 (to 6)
    # 000026  LOAD_GLOBAL 1 (NULL + cleanup)
    # 000036  LOAD_FAST 2 (item)
    # 000038  CALL 1
    # 000046  POP_TOP
    # 000048  JUMP_BACKWARD 22 (to 6)
    # 000050  LOAD_GLOBAL 3 (NULL + action)
    # 000060  LOAD_FAST 2 (item)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  LOAD_FAST 1 (flag)
    # 000074  POP_JUMP_IF_TRUE 1 (to 78)
    # 000076  JUMP_BACKWARD 36 (to 6)
    # 000078  LOAD_GLOBAL 1 (NULL + cleanup)
    # 000088  LOAD_FAST 2 (item)
    # 000090  CALL 1
    # 000098  POP_TOP
    # 000100  JUMP_BACKWARD 48 (to 6)
    # 000102  END_FOR
    # 000104  LOAD_GLOBAL 5 (NULL + following)
    # 000114  CALL 0
    # 000122  POP_TOP
    # 000124  RETURN_CONST 0 (None)
    # 000126  PUSH_EXC_INFO
    # 000128  LOAD_FAST 1 (flag)
    # 000130  POP_JUMP_IF_FALSE 12 (to 156)
    # 000132  LOAD_GLOBAL 1 (NULL + cleanup)
    # 000142  LOAD_FAST 2 (item)
    # 000144  CALL 1
    # 000152  POP_TOP
    # 000154  RERAISE 0
    # 000156  RERAISE 0
    # 000158  COPY 3
    # 000160  POP_EXCEPT
    # 000162  RERAISE 1
    # exception table: 13 encoded bytes (validated)
    # exception bytes +0: 87 02 3f 02 99 0b 3f 02 bf 10 41 0f 05
