# INCOMPLETE Python module; marked fallback bodies are not recovered source
if first:
    one()
else:
    def opaque(value=seed):
        # FALLBACK code object 1; creation site recovered; body unavailable
        # finally/with cleanup requires P8 pending-exit recovery
        ...
        # CPython 3.12, first line 6; 134 code bytes
        # 000000  RESUME 0
        # 000002  LOAD_FAST 0 (value)
        # 000004  BEFORE_WITH
        # 000006  POP_TOP
        # 000008  NOP
        # 000010  LOAD_GLOBAL 1 (NULL + action)
        # 000020  CALL 0
        # 000028  POP_TOP
        # 000030  LOAD_FAST 0 (value)
        # 000032  POP_JUMP_IF_FALSE 11 (to 56)
        # 000034  LOAD_GLOBAL 3 (NULL + cleanup)
        # 000044  CALL 0
        # 000052  POP_TOP
        # 000054  NOP
        # 000056  LOAD_CONST 0 (None)
        # 000058  LOAD_CONST 0 (None)
        # 000060  LOAD_CONST 0 (None)
        # 000062  CALL 2
        # 000070  POP_TOP
        # 000072  RETURN_CONST 0 (None)
        # 000074  PUSH_EXC_INFO
        # 000076  LOAD_FAST 0 (value)
        # 000078  POP_JUMP_IF_FALSE 11 (to 102)
        # 000080  LOAD_GLOBAL 3 (NULL + cleanup)
        # 000090  CALL 0
        # 000098  POP_TOP
        # 000100  RERAISE 0
        # 000102  RERAISE 0
        # 000104  COPY 3
        # 000106  POP_EXCEPT
        # 000108  RERAISE 1
        # 000110  PUSH_EXC_INFO
        # 000112  WITH_EXCEPT_START
        # 000114  POP_JUMP_IF_TRUE 1 (to 118)
        # 000116  RERAISE 2
        # 000118  POP_TOP
        # 000120  POP_EXCEPT
        # 000122  POP_TOP
        # 000124  POP_TOP
        # 000126  RETURN_CONST 0 (None)
        # 000128  COPY 3
        # 000130  POP_EXCEPT
        # 000132  RERAISE 1
        # exception table: 25 encoded bytes (validated)
        # exception bytes +0: 83 01 37 03 85 0a 25 02 8f 0d 37 03 a5 0f 34 05
        # exception bytes +16: b4 03 37 03 b7 05 41 00 07
    if second:
        two()
    elif third:
        three()
    else:
        four()
finish()
