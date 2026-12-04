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
    # CPython 3.10, first line 15; 68 code bytes
    # 000000  LOAD_NAME 0 (__name__)
    # 000002  STORE_NAME 1 (__module__)
    # 000004  LOAD_CONST 0 (Choice)
    # 000006  STORE_NAME 2 (__qualname__)
    # 000008  LOAD_NAME 3 (first)
    # 000010  POP_JUMP_IF_FALSE 12 (to 24)
    # 000012  LOAD_CONST 1 (1)
    # 000014  STORE_NAME 4 (value)
    # 000016  LOAD_NAME 4 (value)
    # 000018  STORE_NAME 7 (following)
    # 000020  LOAD_CONST 5 (None)
    # 000022  RETURN_VALUE
    # 000024  LOAD_NAME 5 (second)
    # 000026  POP_JUMP_IF_FALSE 20 (to 40)
    # 000028  LOAD_CONST 2 (2)
    # 000030  STORE_NAME 4 (value)
    # 000032  LOAD_NAME 4 (value)
    # 000034  STORE_NAME 7 (following)
    # 000036  LOAD_CONST 5 (None)
    # 000038  RETURN_VALUE
    # 000040  LOAD_NAME 6 (third)
    # 000042  POP_JUMP_IF_FALSE 28 (to 56)
    # 000044  LOAD_CONST 3 (3)
    # 000046  STORE_NAME 4 (value)
    # 000048  LOAD_NAME 4 (value)
    # 000050  STORE_NAME 7 (following)
    # 000052  LOAD_CONST 5 (None)
    # 000054  RETURN_VALUE
    # 000056  LOAD_CONST 4 (4)
    # 000058  STORE_NAME 4 (value)
    # 000060  LOAD_NAME 4 (value)
    # 000062  STORE_NAME 7 (following)
    # 000064  LOAD_CONST 5 (None)
    # 000066  RETURN_VALUE
