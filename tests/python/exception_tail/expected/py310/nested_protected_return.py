# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, left, right):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 3; 72 code bytes
    # 000000  SETUP_FINALLY 25 (to 52)
    # 000002  LOAD_FAST 1 (left)
    # 000004  POP_JUMP_IF_FALSE 19 (to 38)
    # 000006  LOAD_FAST 2 (right)
    # 000008  POP_JUMP_IF_FALSE 12 (to 24)
    # 000010  LOAD_FAST 0 (action)
    # 000012  LOAD_CONST 1 (1)
    # 000014  CALL_FUNCTION 1
    # 000016  STORE_FAST 3 (value)
    # 000018  POP_BLOCK
    # 000020  LOAD_FAST 3 (value)
    # 000022  RETURN_VALUE
    # 000024  LOAD_FAST 0 (action)
    # 000026  LOAD_CONST 2 (2)
    # 000028  CALL_FUNCTION 1
    # 000030  STORE_FAST 3 (value)
    # 000032  POP_BLOCK
    # 000034  LOAD_FAST 3 (value)
    # 000036  RETURN_VALUE
    # 000038  LOAD_FAST 0 (action)
    # 000040  LOAD_CONST 3 (3)
    # 000042  CALL_FUNCTION 1
    # 000044  STORE_FAST 3 (value)
    # 000046  POP_BLOCK
    # 000048  LOAD_FAST 3 (value)
    # 000050  RETURN_VALUE
    # 000052  DUP_TOP
    # 000054  LOAD_GLOBAL 0 (LookupError)
    # 000056  JUMP_IF_NOT_EXC_MATCH 35 (to 70)
    # 000058  POP_TOP
    # 000060  POP_TOP
    # 000062  POP_TOP
    # 000064  POP_EXCEPT
    # 000066  LOAD_CONST 0 (None)
    # 000068  RETURN_VALUE
    # 000070  RERAISE 0
