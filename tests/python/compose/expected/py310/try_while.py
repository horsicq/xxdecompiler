# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 5; 70 code bytes
    # 000000  SETUP_FINALLY 21 (to 44)
    # 000002  LOAD_FAST 0 (value)
    # 000004  POP_JUMP_IF_FALSE 19 (to 38)
    # 000006  LOAD_GLOBAL 0 (stop)
    # 000008  LOAD_FAST 0 (value)
    # 000010  CALL_FUNCTION 1
    # 000012  POP_JUMP_IF_FALSE 10 (to 20)
    # 000014  POP_BLOCK
    # 000016  LOAD_FAST 0 (value)
    # 000018  RETURN_VALUE
    # 000020  LOAD_GLOBAL 1 (step)
    # 000022  LOAD_FAST 0 (value)
    # 000024  CALL_FUNCTION 1
    # 000026  STORE_FAST 0 (value)
    # 000028  LOAD_FAST 0 (value)
    # 000030  POP_JUMP_IF_TRUE 3 (to 6)
    # 000032  POP_BLOCK
    # 000034  LOAD_FAST 0 (value)
    # 000036  RETURN_VALUE
    # 000038  POP_BLOCK
    # 000040  LOAD_FAST 0 (value)
    # 000042  RETURN_VALUE
    # 000044  DUP_TOP
    # 000046  LOAD_GLOBAL 2 (ValueError)
    # 000048  JUMP_IF_NOT_EXC_MATCH 34 (to 68)
    # 000050  POP_TOP
    # 000052  POP_TOP
    # 000054  POP_TOP
    # 000056  LOAD_GLOBAL 3 (recover)
    # 000058  CALL_FUNCTION 0
    # 000060  POP_TOP
    # 000062  POP_EXCEPT
    # 000064  LOAD_FAST 0 (value)
    # 000066  RETURN_VALUE
    # 000068  RERAISE 0
