# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(values):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 5; 60 code bytes
    # 000000  LOAD_FAST 0 (values)
    # 000002  GET_ITER
    # 000004  FOR_ITER 25 (to 56)
    # 000006  STORE_FAST 1 (value)
    # 000008  SETUP_FINALLY 6 (to 22)
    # 000010  LOAD_GLOBAL 0 (use)
    # 000012  LOAD_FAST 1 (value)
    # 000014  CALL_FUNCTION 1
    # 000016  POP_TOP
    # 000018  POP_BLOCK
    # 000020  JUMP_ABSOLUTE 2 (to 4)
    # 000022  DUP_TOP
    # 000024  LOAD_GLOBAL 1 (ValueError)
    # 000026  JUMP_IF_NOT_EXC_MATCH 27 (to 54)
    # 000028  POP_TOP
    # 000030  POP_TOP
    # 000032  POP_TOP
    # 000034  LOAD_GLOBAL 2 (stop)
    # 000036  LOAD_FAST 1 (value)
    # 000038  CALL_FUNCTION 1
    # 000040  POP_JUMP_IF_FALSE 25 (to 50)
    # 000042  POP_EXCEPT
    # 000044  POP_TOP
    # 000046  LOAD_FAST 0 (values)
    # 000048  RETURN_VALUE
    # 000050  POP_EXCEPT
    # 000052  JUMP_ABSOLUTE 2 (to 4)
    # 000054  RERAISE 0
    # 000056  LOAD_FAST 0 (values)
    # 000058  RETURN_VALUE
