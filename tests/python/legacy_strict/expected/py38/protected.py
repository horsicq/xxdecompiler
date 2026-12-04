# INCOMPLETE Python module; marked fallback bodies are not recovered source
def lookup(container, key):
    try:
        value = container[key]
    except KeyError:
        return None
    return value
def collected(items, consume):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.8, first line 11; 62 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 52 (to 58) | 000006  STORE_FAST 2 (item) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (consume) | 000012  LOAD_FAST 2 (item) | 000014  CALL_FUNCTION 1 | 000016  POP_TOP | 000018  POP_BLOCK | 000020  JUMP_FORWARD 26 (to 48) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (ValueError) | 000026  COMPARE_OP 10 (exception match) | 000028  POP_JUMP_IF_FALSE 46 (to 46) | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_EXCEPT | 000038  POP_TOP | 000040  JUMP_ABSOLUTE 58 (to 58) | 000042  POP_EXCEPT | 000044  JUMP_ABSOLUTE 4 (to 4) | 000046  END_FINALLY | 000048  LOAD_FAST 1 (consume) | 000050  LOAD_CONST 0 (None) | 000052  CALL_FUNCTION 1 | 000054  POP_TOP | 000056  JUMP_ABSOLUTE 4 (to 4) | 000058  LOAD_CONST 0 (None) | 000060  RETURN_VALUE | 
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
