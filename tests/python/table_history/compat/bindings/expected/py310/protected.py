# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.10, first line 1; 116 code bytes
# 000000  LOAD_NAME 0 (guard)
# 000002  SETUP_WITH 26 (to 56)
# 000004  POP_TOP
# 000006  SETUP_FINALLY 10 (to 28)
# 000008  LOAD_NAME 1 (action)
# 000010  CALL_FUNCTION 0
# 000012  POP_TOP
# 000014  POP_BLOCK
# 000016  LOAD_NAME 0 (guard)
# 000018  POP_JUMP_IF_FALSE 13 (to 26)
# 000020  LOAD_NAME 2 (cleanup)
# 000022  CALL_FUNCTION 0
# 000024  POP_TOP
# 000026  JUMP_FORWARD 7 (to 42)
# 000028  LOAD_NAME 0 (guard)
# 000030  POP_JUMP_IF_FALSE 20 (to 40)
# 000032  LOAD_NAME 2 (cleanup)
# 000034  CALL_FUNCTION 0
# 000036  POP_TOP
# 000038  RERAISE 0
# 000040  RERAISE 0
# 000042  POP_BLOCK
# 000044  LOAD_CONST 0 (None)
# 000046  DUP_TOP
# 000048  DUP_TOP
# 000050  CALL_FUNCTION 3
# 000052  POP_TOP
# 000054  JUMP_FORWARD 8 (to 72)
# 000056  WITH_EXCEPT_START
# 000058  POP_JUMP_IF_TRUE 31 (to 62)
# 000060  RERAISE 1
# 000062  POP_TOP
# 000064  POP_TOP
# 000066  POP_TOP
# 000068  POP_EXCEPT
# 000070  POP_TOP
# 000072  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000074  LOAD_CONST 2 (protected_return)
# 000076  MAKE_FUNCTION 0
# 000078  STORE_NAME 3 (protected_return)
# 000080  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000082  LOAD_CONST 4 (protected_store)
# 000084  MAKE_FUNCTION 0
# 000086  STORE_NAME 4 (protected_store)
# 000088  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000090  LOAD_CONST 6 (protected_else)
# 000092  MAKE_FUNCTION 0
# 000094  STORE_NAME 5 (protected_else)
# 000096  LOAD_CONST 7 (<marshal kind 19, count 0>)
# 000098  LOAD_CONST 8 (protected_bare)
# 000100  MAKE_FUNCTION 0
# 000102  STORE_NAME 6 (protected_bare)
# 000104  LOAD_CONST 9 (<marshal kind 19, count 0>)
# 000106  LOAD_CONST 10 (protected_loop_marker)
# 000108  MAKE_FUNCTION 0
# 000110  STORE_NAME 7 (protected_loop_marker)
# 000112  LOAD_CONST 0 (None)
# 000114  RETURN_VALUE
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected_return(value):
    try:
        return value + 1
    except ValueError:
        return 0
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected_store(value):
    try:
        result = transform(value)
    except ValueError:
        result = value
    return result
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected_else(value):
    try:
        transform(value)
    except ValueError:
        return 0
    else:
        return value + 1
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected_bare(value):
    try:
        return transform(value)
    except:
        return value
# FALLBACK detached definition; defaults, annotations, decorators and bases unknown
def protected_loop_marker(obj):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # detached protected backedge targets an unproven leading loop marker
    ...
    # CPython 3.10, first line 42; 44 code bytes
    # 000000  NOP
    # 000002  SETUP_FINALLY 6 (to 16)
    # 000004  LOAD_FAST 0 (obj)
    # 000006  LOAD_METHOD 0 (next)
    # 000008  CALL_METHOD 0
    # 000010  STORE_FAST 1 (value)
    # 000012  POP_BLOCK
    # 000014  JUMP_FORWARD 9 (to 34)
    # 000016  DUP_TOP
    # 000018  LOAD_GLOBAL 1 (ValueError)
    # 000020  JUMP_IF_NOT_EXC_MATCH 16 (to 32)
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  POP_EXCEPT
    # 000030  JUMP_ABSOLUTE 0 (to 0)
    # 000032  RERAISE 0
    # 000034  LOAD_GLOBAL 2 (consume)
    # 000036  LOAD_FAST 1 (value)
    # 000038  CALL_FUNCTION 1
    # 000040  POP_TOP
    # 000042  JUMP_ABSOLUTE 1 (to 2)
