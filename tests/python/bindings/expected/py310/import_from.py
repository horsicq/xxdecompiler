# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.10, first line 1; 104 code bytes
# 000000  LOAD_CONST 0 (0)
# 000002  LOAD_CONST 1 (<marshal kind 14, count 1>)
# 000004  IMPORT_NAME 0 (invented_package)
# 000006  IMPORT_FROM 1 (implementation)
# 000008  STORE_NAME 2 (backend)
# 000010  POP_TOP
# 000012  LOAD_NAME 3 (guard)
# 000014  SETUP_WITH 26 (to 68)
# 000016  POP_TOP
# 000018  SETUP_FINALLY 10 (to 40)
# 000020  LOAD_NAME 4 (action)
# 000022  CALL_FUNCTION 0
# 000024  POP_TOP
# 000026  POP_BLOCK
# 000028  LOAD_NAME 3 (guard)
# 000030  POP_JUMP_IF_FALSE 19 (to 38)
# 000032  LOAD_NAME 5 (cleanup)
# 000034  CALL_FUNCTION 0
# 000036  POP_TOP
# 000038  JUMP_FORWARD 7 (to 54)
# 000040  LOAD_NAME 3 (guard)
# 000042  POP_JUMP_IF_FALSE 26 (to 52)
# 000044  LOAD_NAME 5 (cleanup)
# 000046  CALL_FUNCTION 0
# 000048  POP_TOP
# 000050  RERAISE 0
# 000052  RERAISE 0
# 000054  POP_BLOCK
# 000056  LOAD_CONST 2 (None)
# 000058  DUP_TOP
# 000060  DUP_TOP
# 000062  CALL_FUNCTION 3
# 000064  POP_TOP
# 000066  JUMP_FORWARD 8 (to 84)
# 000068  WITH_EXCEPT_START
# 000070  POP_JUMP_IF_TRUE 37 (to 74)
# 000072  RERAISE 1
# 000074  POP_TOP
# 000076  POP_TOP
# 000078  POP_TOP
# 000080  POP_EXCEPT
# 000082  POP_TOP
# 000084  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000086  LOAD_CONST 4 (imported)
# 000088  MAKE_FUNCTION 0
# 000090  STORE_NAME 6 (imported)
# 000092  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000094  LOAD_CONST 6 (safe)
# 000096  MAKE_FUNCTION 0
# 000098  STORE_NAME 7 (safe)
# 000100  LOAD_CONST 2 (None)
# 000102  RETURN_VALUE
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def imported(value):
    return backend.transform(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
