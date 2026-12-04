# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(value, items):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy protected comparison negation would change the raw comparison operand
    ...
    # CPython 3.8, first line 3; 54 code bytes
    # 000000  SETUP_FINALLY 16 (to 18) | 000002  LOAD_FAST 0 (value) | 000004  LOAD_FAST 1 (items) | 000006  COMPARE_OP 7 (not in) | 000008  POP_JUMP_IF_FALSE 14 (to 14) | 000010  LOAD_GLOBAL 0 (AssertionError) | 000012  RAISE_VARARGS 1 | 000014  POP_BLOCK | 000016  JUMP_FORWARD 32 (to 50) | 000018  DUP_TOP | 000020  LOAD_GLOBAL 1 (ValueError) | 000022  LOAD_GLOBAL 0 (AssertionError) | 000024  BUILD_TUPLE 2 | 000026  COMPARE_OP 10 (exception match) | 000028  POP_JUMP_IF_FALSE 48 (to 48) | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_TOP | 000036  LOAD_GLOBAL 2 (RuntimeError) | 000038  LOAD_FAST 0 (value) | 000040  CALL_FUNCTION 1 | 000042  RAISE_VARARGS 1 | 000044  POP_EXCEPT | 000046  JUMP_FORWARD 2 (to 50) | 000048  END_FINALLY | 000050  LOAD_CONST 0 (None) | 000052  RETURN_VALUE | 
