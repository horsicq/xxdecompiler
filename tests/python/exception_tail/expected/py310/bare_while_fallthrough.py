# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, predicate):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy bare-handler loop boundary is not proven
    ...
    # CPython 3.10, first line 3; 58 code bytes
    # 000000  LOAD_FAST 1 (predicate)
    # 000002  CALL_FUNCTION 0
    # 000004  POP_JUMP_IF_FALSE 27 (to 54)
    # 000006  SETUP_FINALLY 6 (to 20)
    # 000008  LOAD_FAST 0 (action)
    # 000010  LOAD_CONST 1 (1)
    # 000012  CALL_FUNCTION 1
    # 000014  POP_TOP
    # 000016  POP_BLOCK
    # 000018  JUMP_FORWARD 8 (to 36)
    # 000020  POP_TOP
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  LOAD_FAST 0 (action)
    # 000028  LOAD_CONST 2 (2)
    # 000030  CALL_FUNCTION 1
    # 000032  POP_TOP
    # 000034  POP_EXCEPT
    # 000036  LOAD_FAST 0 (action)
    # 000038  LOAD_CONST 3 (3)
    # 000040  CALL_FUNCTION 1
    # 000042  POP_TOP
    # 000044  LOAD_FAST 1 (predicate)
    # 000046  CALL_FUNCTION 0
    # 000048  POP_JUMP_IF_TRUE 3 (to 6)
    # 000050  LOAD_CONST 0 (None)
    # 000052  RETURN_VALUE
    # 000054  LOAD_CONST 0 (None)
    # 000056  RETURN_VALUE
