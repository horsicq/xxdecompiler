# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(items, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.11, first line 3; 200 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 80 (to 168)
    # 000008  STORE_FAST 2 (item)
    # 000010  NOP
    # 000012  LOAD_FAST 1 (flag)
    # 000014  POP_JUMP_FORWARD_IF_FALSE 20 (to 56)
    # 000016  NOP
    # 000018  LOAD_FAST 1 (flag)
    # 000020  POP_JUMP_FORWARD_IF_FALSE 15 (to 52)
    # 000022  LOAD_GLOBAL 1 (NULL + cleanup)
    # 000034  LOAD_FAST 2 (item)
    # 000036  PRECALL 1
    # 000040  CALL 1
    # 000050  POP_TOP
    # 000052  POP_TOP
    # 000054  JUMP_FORWARD 56 (to 168)
    # 000056  LOAD_GLOBAL 3 (NULL + action)
    # 000068  LOAD_FAST 2 (item)
    # 000070  PRECALL 1
    # 000074  CALL 1
    # 000084  POP_TOP
    # 000086  LOAD_FAST 1 (flag)
    # 000088  POP_JUMP_FORWARD_IF_FALSE 15 (to 120)
    # 000090  LOAD_GLOBAL 1 (NULL + cleanup)
    # 000102  LOAD_FAST 2 (item)
    # 000104  PRECALL 1
    # 000108  CALL 1
    # 000118  POP_TOP
    # 000120  JUMP_BACKWARD 58 (to 6)
    # 000122  PUSH_EXC_INFO
    # 000124  LOAD_FAST 1 (flag)
    # 000126  POP_JUMP_FORWARD_IF_FALSE 16 (to 160)
    # 000128  LOAD_GLOBAL 1 (NULL + cleanup)
    # 000140  LOAD_FAST 2 (item)
    # 000142  PRECALL 1
    # 000146  CALL 1
    # 000156  POP_TOP
    # 000158  RERAISE 0
    # 000160  RERAISE 0
    # 000162  COPY 3
    # 000164  POP_EXCEPT
    # 000166  RERAISE 1
    # 000168  LOAD_GLOBAL 5 (NULL + following)
    # 000180  PRECALL 0
    # 000184  CALL 0
    # 000194  POP_TOP
    # 000196  LOAD_CONST 0 (None)
    # 000198  RETURN_VALUE
    # exception table: 13 encoded bytes (validated)
    # exception bytes +0: 86 02 3d 02 9c 0f 3d 02 bd 14 41 11 05
