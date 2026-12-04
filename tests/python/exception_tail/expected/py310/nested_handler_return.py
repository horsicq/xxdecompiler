# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, left, right, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy handler has cloned effectful continuations requiring exit provenance
    ...
    # CPython 3.10, first line 3; 72 code bytes
    # 000000  SETUP_FINALLY 7 (to 16)
    # 000002  LOAD_FAST 0 (action)
    # 000004  LOAD_CONST 1 (1)
    # 000006  CALL_FUNCTION 1
    # 000008  POP_TOP
    # 000010  POP_BLOCK
    # 000012  LOAD_FAST 3 (value)
    # 000014  RETURN_VALUE
    # 000016  DUP_TOP
    # 000018  LOAD_GLOBAL 0 (LookupError)
    # 000020  JUMP_IF_NOT_EXC_MATCH 35 (to 70)
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  LOAD_FAST 1 (left)
    # 000030  POP_JUMP_IF_FALSE 28 (to 56)
    # 000032  LOAD_FAST 2 (right)
    # 000034  POP_JUMP_IF_FALSE 21 (to 42)
    # 000036  POP_EXCEPT
    # 000038  LOAD_CONST 0 (None)
    # 000040  RETURN_VALUE
    # 000042  LOAD_FAST 0 (action)
    # 000044  LOAD_CONST 2 (2)
    # 000046  CALL_FUNCTION 1
    # 000048  STORE_FAST 3 (value)
    # 000050  POP_EXCEPT
    # 000052  LOAD_FAST 3 (value)
    # 000054  RETURN_VALUE
    # 000056  LOAD_FAST 0 (action)
    # 000058  LOAD_CONST 3 (3)
    # 000060  CALL_FUNCTION 1
    # 000062  STORE_FAST 3 (value)
    # 000064  POP_EXCEPT
    # 000066  LOAD_FAST 3 (value)
    # 000068  RETURN_VALUE
    # 000070  RERAISE 0
