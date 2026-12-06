# INCOMPLETE Python module; marked fallback bodies are not recovered source
def converted_result(items, action, convert):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.10, first line 3; 88 code bytes
    # 000000  LOAD_FAST 0 (items)
    # 000002  GET_ITER
    # 000004  FOR_ITER 37 (to 80)
    # 000006  STORE_FAST 3 (item)
    # 000008  SETUP_FINALLY 6 (to 22)
    # 000010  LOAD_FAST 1 (action)
    # 000012  LOAD_FAST 3 (item)
    # 000014  CALL_FUNCTION 1
    # 000016  STORE_FAST 4 (data)
    # 000018  POP_BLOCK
    # 000020  JUMP_FORWARD 9 (to 40)
    # 000022  DUP_TOP
    # 000024  LOAD_GLOBAL 0 (LookupError)
    # 000026  JUMP_IF_NOT_EXC_MATCH 19 (to 38)
    # 000028  POP_TOP
    # 000030  POP_TOP
    # 000032  POP_TOP
    # 000034  POP_EXCEPT
    # 000036  JUMP_ABSOLUTE 2 (to 4)
    # 000038  RERAISE 0
    # 000040  LOAD_FAST 4 (data)
    # 000042  POP_JUMP_IF_FALSE 27 (to 54)
    # 000044  LOAD_FAST 2 (convert)
    # 000046  LOAD_FAST 4 (data)
    # 000048  CALL_FUNCTION 1
    # 000050  STORE_FAST 5 (value)
    # 000052  JUMP_FORWARD 2 (to 58)
    # 000054  LOAD_CONST 0 (None)
    # 000056  STORE_FAST 5 (value)
    # 000058  LOAD_FAST 5 (value)
    # 000060  LOAD_CONST 0 (None)
    # 000062  IS_OP 0
    # 000064  POP_JUMP_IF_FALSE 34 (to 68)
    # 000066  JUMP_ABSOLUTE 2 (to 4)
    # 000068  LOAD_FAST 5 (value)
    # 000070  LOAD_FAST 3 (item)
    # 000072  BUILD_TUPLE 2
    # 000074  ROT_TWO
    # 000076  POP_TOP
    # 000078  RETURN_VALUE
    # 000080  LOAD_GLOBAL 1 (ValueError)
    # 000082  LOAD_CONST 1 (no result)
    # 000084  CALL_FUNCTION 1
    # 000086  RAISE_VARARGS 1
