# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(items, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.11, first line 3; 198 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 79 (to 166)
    # 000008  STORE_FAST 2 (item)
    # 000010  NOP
    # 000012  LOAD_FAST 1 (flag)
    # 000014  POP_JUMP_FORWARD_IF_FALSE 19 (to 54)
    # 000016  NOP
    # 000018  LOAD_FAST 1 (flag)
    # 000020  POP_JUMP_FORWARD_IF_FALSE 15 (to 52)
    # 000022  LOAD_GLOBAL 1 (NULL + cleanup)
    # 000034  LOAD_FAST 2 (item)
    # 000036  PRECALL 1
    # 000040  CALL 1
    # 000050  POP_TOP
    # 000052  JUMP_BACKWARD 24 (to 6)
    # 000054  LOAD_GLOBAL 3 (NULL + action)
    # 000066  LOAD_FAST 2 (item)
    # 000068  PRECALL 1
    # 000072  CALL 1
    # 000082  POP_TOP
    # 000084  LOAD_FAST 1 (flag)
    # 000086  POP_JUMP_FORWARD_IF_FALSE 15 (to 118)
    # 000088  LOAD_GLOBAL 1 (NULL + cleanup)
    # 000100  LOAD_FAST 2 (item)
    # 000102  PRECALL 1
    # 000106  CALL 1
    # 000116  POP_TOP
    # 000118  JUMP_BACKWARD 57 (to 6)
    # 000120  PUSH_EXC_INFO
    # 000122  LOAD_FAST 1 (flag)
    # 000124  POP_JUMP_FORWARD_IF_FALSE 16 (to 158)
    # 000126  LOAD_GLOBAL 1 (NULL + cleanup)
    # 000138  LOAD_FAST 2 (item)
    # 000140  PRECALL 1
    # 000144  CALL 1
    # 000154  POP_TOP
    # 000156  RERAISE 0
    # 000158  RERAISE 0
    # 000160  COPY 3
    # 000162  POP_EXCEPT
    # 000164  RERAISE 1
    # 000166  LOAD_GLOBAL 5 (NULL + following)
    # 000178  PRECALL 0
    # 000182  CALL 0
    # 000192  POP_TOP
    # 000194  LOAD_CONST 0 (None)
    # 000196  RETURN_VALUE
    # exception table: 13 encoded bytes (validated)
    # exception bytes +0: 86 02 3c 02 9b 0f 3c 02 bc 14 41 10 05
