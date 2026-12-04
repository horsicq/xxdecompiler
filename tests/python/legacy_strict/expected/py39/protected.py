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
    # CPython 3.9, first line 11; 60 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 50 (to 56) | 000006  STORE_FAST 2 (item) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (consume) | 000012  LOAD_FAST 2 (item) | 000014  CALL_FUNCTION 1 | 000016  POP_TOP | 000018  POP_BLOCK | 000020  JUMP_FORWARD 24 (to 46) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (ValueError) | 000026  JUMP_IF_NOT_EXC_MATCH 44 (to 44) | 000028  POP_TOP | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_EXCEPT | 000036  POP_TOP | 000038  JUMP_ABSOLUTE 56 (to 56) | 000040  POP_EXCEPT | 000042  JUMP_ABSOLUTE 4 (to 4) | 000044  RERAISE | 000046  LOAD_FAST 1 (consume) | 000048  LOAD_CONST 0 (None) | 000050  CALL_FUNCTION 1 | 000052  POP_TOP | 000054  JUMP_ABSOLUTE 4 (to 4) | 000056  LOAD_CONST 0 (None) | 000058  RETURN_VALUE | 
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
