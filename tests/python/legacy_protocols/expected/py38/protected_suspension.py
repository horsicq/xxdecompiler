# INCOMPLETE Python module; marked fallback bodies are not recovered source
def protected(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy suspension across an exception-protected region lacks a resume/exit proof
    ...
    if False:
        yield None
    # CPython 3.8, first line 3; 38 code bytes
    # 000000  SETUP_FINALLY 10 (to 12) | 000002  LOAD_FAST 0 (value) | 000004  YIELD_VALUE | 000006  POP_TOP | 000008  POP_BLOCK | 000010  JUMP_FORWARD 22 (to 34) | 000012  DUP_TOP | 000014  LOAD_GLOBAL 0 (ValueError) | 000016  COMPARE_OP 10 (exception match) | 000018  POP_JUMP_IF_FALSE 32 (to 32) | 000020  POP_TOP | 000022  POP_TOP | 000024  POP_TOP | 000026  POP_EXCEPT | 000028  LOAD_CONST 0 (None) | 000030  RETURN_VALUE | 000032  END_FINALLY | 000034  LOAD_CONST 0 (None) | 000036  RETURN_VALUE | 
def expanded(callback, values, options):
    (yield callback(7, *values, **options))
    return None
def keyword_only(callback, options):
    (yield callback(**options))
    return None
def following(value):
    return value * 29
