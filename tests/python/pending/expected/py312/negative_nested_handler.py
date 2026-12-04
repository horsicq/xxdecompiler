# INCOMPLETE Python module; marked fallback bodies are not recovered source
def acquire(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 5; 164 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (value)
    # 000008  POP_JUMP_IF_FALSE 22 (to 54)
    # 000010  LOAD_GLOBAL 1 (NULL + use)
    # 000020  LOAD_FAST 0 (value)
    # 000022  CALL 1
    # 000030  LOAD_GLOBAL 3 (NULL + cleanup)
    # 000040  LOAD_FAST 0 (value)
    # 000042  CALL 1
    # 000050  POP_TOP
    # 000052  RETURN_VALUE
    # 000054  NOP
    # 000056  LOAD_GLOBAL 3 (NULL + cleanup)
    # 000066  LOAD_FAST 0 (value)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  RETURN_CONST 0 (None)
    # 000080  PUSH_EXC_INFO
    # 000082  LOAD_GLOBAL 4 (ValueError)
    # 000092  CHECK_EXC_MATCH
    # 000094  POP_JUMP_IF_FALSE 14 (to 124)
    # 000096  POP_TOP
    # 000098  LOAD_GLOBAL 7 (NULL + handle)
    # 000108  LOAD_FAST 0 (value)
    # 000110  CALL 1
    # 000118  POP_TOP
    # 000120  POP_EXCEPT
    # 000122  JUMP_BACKWARD 34 (to 56)
    # 000124  RERAISE 0
    # 000126  COPY 3
    # 000128  POP_EXCEPT
    # 000130  RERAISE 1
    # 000132  PUSH_EXC_INFO
    # 000134  LOAD_GLOBAL 3 (NULL + cleanup)
    # 000144  LOAD_FAST 0 (value)
    # 000146  CALL 1
    # 000154  POP_TOP
    # 000156  RERAISE 0
    # 000158  COPY 3
    # 000160  POP_EXCEPT
    # 000162  RERAISE 1
    # exception table: 33 encoded bytes (validated)
    # exception bytes +0: 83 0c 28 00 9b 01 41 02 00 a8 14 3f 03 bc 02 41
    # exception bytes +16: 02 00 be 01 3f 03 bf 03 41 02 00 c1 02 0d 41 0f
    # exception bytes +32: 03
