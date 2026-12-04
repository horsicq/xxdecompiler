# INCOMPLETE Python module; marked fallback bodies are not recovered source
def lookup(container, key):
    try:
        value = container[key]
    except KeyError:
        return None
    return value
def collected(items, consume):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # legacy loop and protected block interleaving is not proven
    ...
    # CPython 3.6, first line 11; 62 code bytes
    # 000000  SETUP_LOOP 56 (to 58) | 000002  LOAD_FAST 0 (items) | 000004  GET_ITER | 000006  FOR_ITER 48 (to 56) | 000008  STORE_FAST 2 (item) | 000010  SETUP_EXCEPT 12 (to 24) | 000012  LOAD_FAST 1 (consume) | 000014  LOAD_FAST 2 (item) | 000016  CALL_FUNCTION 1 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  JUMP_FORWARD 22 (to 46) | 000024  DUP_TOP | 000026  LOAD_GLOBAL 0 (ValueError) | 000028  COMPARE_OP 10 (exception match) | 000030  POP_JUMP_IF_FALSE 44 (to 44) | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_TOP | 000038  BREAK_LOOP | 000040  POP_EXCEPT | 000042  JUMP_ABSOLUTE 6 (to 6) | 000044  END_FINALLY | 000046  LOAD_FAST 1 (consume) | 000048  LOAD_CONST 0 (None) | 000050  CALL_FUNCTION 1 | 000052  POP_TOP | 000054  JUMP_ABSOLUTE 6 (to 6) | 000056  POP_BLOCK | 000058  LOAD_CONST 0 (None) | 000060  RETURN_VALUE | 
def protected_return(call):
    try:
        call()
    except ValueError:
        return False
    else:
        return True
def duplicate_exit(call):
    try:
        call()
    except LookupError:
        return None
    return None
