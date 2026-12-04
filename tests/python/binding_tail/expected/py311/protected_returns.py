# INCOMPLETE Python module; marked fallback bodies are not recovered source
import invented_backend as backend
with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()
def protected_arm(flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # bare-handler implicit None copies require an unfactored enclosing else
    ...
    # CPython 3.11, first line 12; 126 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (flag)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 44 (to 94)
    # 000006  NOP
    # 000008  LOAD_GLOBAL 1 (NULL + action)
    # 000020  PRECALL 0
    # 000024  CALL 0
    # 000034  POP_TOP
    # 000036  LOAD_CONST 0 (None)
    # 000038  RETURN_VALUE
    # 000040  PUSH_EXC_INFO
    # 000042  POP_TOP
    # 000044  LOAD_GLOBAL 3 (NULL + backend)
    # 000056  LOAD_ATTR 2 (report)
    # 000066  PRECALL 0
    # 000070  CALL 0
    # 000080  POP_TOP
    # 000082  POP_EXCEPT
    # 000084  LOAD_CONST 0 (None)
    # 000086  RETURN_VALUE
    # 000088  COPY 3
    # 000090  POP_EXCEPT
    # 000092  RERAISE 1
    # 000094  LOAD_GLOBAL 7 (NULL + other_action)
    # 000106  PRECALL 0
    # 000110  CALL 0
    # 000120  POP_TOP
    # 000122  LOAD_CONST 0 (None)
    # 000124  RETURN_VALUE
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 84 0e 14 00 94 15 2c 03
def safe(value):
    return value + 1
