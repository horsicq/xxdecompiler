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
# 000072  LOAD_NAME 3 (decorate)
# 000074  LOAD_NAME 4 (factory)
# 000076  CALL_FUNCTION 1
# 000078  LOAD_NAME 5 (seed)
# 000080  BUILD_TUPLE 1
# 000082  LOAD_CONST 1 (value)
# 000084  LOAD_NAME 6 (Value)
# 000086  BUILD_TUPLE 2
# 000088  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000090  LOAD_CONST 3 (detached)
# 000092  MAKE_FUNCTION 5 (defaults, annotations)
# 000094  CALL_FUNCTION 1
# 000096  STORE_NAME 7 (detached)
# 000098  LOAD_BUILD_CLASS
# 000100  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000102  LOAD_CONST 5 (Parent)
# 000104  MAKE_FUNCTION 0
# 000106  LOAD_CONST 5 (Parent)
# 000108  CALL_FUNCTION 2
# 000110  STORE_NAME 8 (Parent)
# 000112  LOAD_CONST 0 (None)
# 000114  RETURN_VALUE
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def detached(value):
    return value + 1
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Parent:
    def method(self, value=seed):
        return value + 2
