# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(first, second, third):
    if first:
        result = 1
    elif second:
        result = 2
    elif third:
        result = 3
    else:
        result = 4
    finish(result)
    return result
class Choice:
    # FALLBACK code object 2; creation site recovered; body unavailable
    # module/class implicit return separates source branches that cannot be flattened
    ...
    # CPython 3.12, first line 15; 62 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_NAME 0 (__name__)
    # 000004  STORE_NAME 1 (__module__)
    # 000006  LOAD_CONST 0 (Choice)
    # 000008  STORE_NAME 2 (__qualname__)
    # 000010  LOAD_NAME 3 (first)
    # 000012  POP_JUMP_IF_FALSE 5 (to 24)
    # 000014  LOAD_CONST 1 (1)
    # 000016  STORE_NAME 4 (value)
    # 000018  LOAD_NAME 4 (value)
    # 000020  STORE_NAME 7 (following)
    # 000022  RETURN_CONST 5 (None)
    # 000024  LOAD_NAME 5 (second)
    # 000026  POP_JUMP_IF_FALSE 5 (to 38)
    # 000028  LOAD_CONST 2 (2)
    # 000030  STORE_NAME 4 (value)
    # 000032  LOAD_NAME 4 (value)
    # 000034  STORE_NAME 7 (following)
    # 000036  RETURN_CONST 5 (None)
    # 000038  LOAD_NAME 6 (third)
    # 000040  POP_JUMP_IF_FALSE 5 (to 52)
    # 000042  LOAD_CONST 3 (3)
    # 000044  STORE_NAME 4 (value)
    # 000046  LOAD_NAME 4 (value)
    # 000048  STORE_NAME 7 (following)
    # 000050  RETURN_CONST 5 (None)
    # 000052  LOAD_CONST 4 (4)
    # 000054  STORE_NAME 4 (value)
    # 000056  LOAD_NAME 4 (value)
    # 000058  STORE_NAME 7 (following)
    # 000060  RETURN_CONST 5 (None)
