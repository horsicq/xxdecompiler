# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.8, first line 3; 60 code bytes
    # 000000  SETUP_FINALLY 44 (to 46) | 000002  SETUP_FINALLY 10 (to 14) | 000004  LOAD_FAST 0 (x) | 000006  CALL_FUNCTION 0 | 000008  POP_TOP | 000010  POP_BLOCK | 000012  JUMP_FORWARD 28 (to 42) | 000014  DUP_TOP | 000016  LOAD_GLOBAL 1 (ValueError) | 000018  COMPARE_OP 10 (exception match) | 000020  POP_JUMP_IF_FALSE 40 (to 40) | 000022  POP_TOP | 000024  POP_TOP | 000026  POP_TOP | 000028  LOAD_FAST 0 (x) | 000030  LOAD_METHOD 2 (fix) | 000032  CALL_METHOD 0 | 000034  POP_TOP | 000036  POP_EXCEPT | 000038  JUMP_FORWARD 2 (to 42) | 000040  END_FINALLY | 000042  POP_BLOCK | 000044  BEGIN_FINALLY | 000046  LOAD_FAST 0 (x) | 000048  LOAD_METHOD 0 (close) | 000050  CALL_METHOD 0 | 000052  POP_TOP | 000054  END_FINALLY | 000056  LOAD_CONST 0 (None) | 000058  RETURN_VALUE | 
