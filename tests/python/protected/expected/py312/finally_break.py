# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(items, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.12, first line 3; 184 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 56 (to 122)
    # 000010  STORE_FAST 2 (item)
    # 000012  NOP
    # 000014  LOAD_FAST 1 (flag)
    # 000016  POP_JUMP_IF_FALSE 26 (to 70)
    # 000018  NOP
    # 000020  LOAD_FAST 1 (flag)
    # 000022  POP_JUMP_IF_FALSE 11 (to 46)
    # 000024  LOAD_GLOBAL 1 (NULL + cleanup)
    # 000034  LOAD_FAST 2 (item)
    # 000036  CALL 1
    # 000044  POP_TOP
    # 000046  POP_TOP
    # 000048  LOAD_GLOBAL 5 (NULL + following)
    # 000058  CALL 0
    # 000066  POP_TOP
    # 000068  RETURN_CONST 0 (None)
    # 000070  LOAD_GLOBAL 3 (NULL + action)
    # 000080  LOAD_FAST 2 (item)
    # 000082  CALL 1
    # 000090  POP_TOP
    # 000092  LOAD_FAST 1 (flag)
    # 000094  POP_JUMP_IF_TRUE 1 (to 98)
    # 000096  JUMP_BACKWARD 46 (to 6)
    # 000098  LOAD_GLOBAL 1 (NULL + cleanup)
    # 000108  LOAD_FAST 2 (item)
    # 000110  CALL 1
    # 000118  POP_TOP
    # 000120  JUMP_BACKWARD 58 (to 6)
    # 000122  END_FOR
    # 000124  LOAD_GLOBAL 5 (NULL + following)
    # 000134  CALL 0
    # 000142  POP_TOP
    # 000144  RETURN_CONST 0 (None)
    # 000146  PUSH_EXC_INFO
    # 000148  LOAD_FAST 1 (flag)
    # 000150  POP_JUMP_IF_FALSE 12 (to 176)
    # 000152  LOAD_GLOBAL 1 (NULL + cleanup)
    # 000162  LOAD_FAST 2 (item)
    # 000164  CALL 1
    # 000172  POP_TOP
    # 000174  RERAISE 0
    # 000176  RERAISE 0
    # 000178  COPY 3
    # 000180  POP_EXCEPT
    # 000182  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 87 02 41 09 02 a3 0b 41 09 02 c1 09 10 41 19 05
