# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.10, first line 1; 102 code bytes
# 000000  LOAD_NAME 0 (replacement)
# 000002  STORE_NAME 1 (super)
# 000004  LOAD_NAME 2 (guard)
# 000006  SETUP_WITH 26 (to 60)
# 000008  POP_TOP
# 000010  SETUP_FINALLY 10 (to 32)
# 000012  LOAD_NAME 3 (action)
# 000014  CALL_FUNCTION 0
# 000016  POP_TOP
# 000018  POP_BLOCK
# 000020  LOAD_NAME 2 (guard)
# 000022  POP_JUMP_IF_FALSE 15 (to 30)
# 000024  LOAD_NAME 4 (cleanup)
# 000026  CALL_FUNCTION 0
# 000028  POP_TOP
# 000030  JUMP_FORWARD 7 (to 46)
# 000032  LOAD_NAME 2 (guard)
# 000034  POP_JUMP_IF_FALSE 22 (to 44)
# 000036  LOAD_NAME 4 (cleanup)
# 000038  CALL_FUNCTION 0
# 000040  POP_TOP
# 000042  RERAISE 0
# 000044  RERAISE 0
# 000046  POP_BLOCK
# 000048  LOAD_CONST 0 (None)
# 000050  DUP_TOP
# 000052  DUP_TOP
# 000054  CALL_FUNCTION 3
# 000056  POP_TOP
# 000058  JUMP_FORWARD 8 (to 76)
# 000060  WITH_EXCEPT_START
# 000062  POP_JUMP_IF_TRUE 33 (to 66)
# 000064  RERAISE 1
# 000066  POP_TOP
# 000068  POP_TOP
# 000070  POP_TOP
# 000072  POP_EXCEPT
# 000074  POP_TOP
# 000076  LOAD_BUILD_CLASS
# 000078  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000080  LOAD_CONST 2 (Forward)
# 000082  MAKE_FUNCTION 0
# 000084  LOAD_CONST 2 (Forward)
# 000086  CALL_FUNCTION 2
# 000088  STORE_NAME 5 (Forward)
# 000090  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000092  LOAD_CONST 4 (safe)
# 000094  MAKE_FUNCTION 0
# 000096  STORE_NAME 6 (safe)
# 000098  LOAD_CONST 0 (None)
# 000100  RETURN_VALUE
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Forward:
    def explicit(self, base, *args, **kwargs):
        return super(base, self).send(*args, **kwargs)
    def implicit(self, value):
        return super().send(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
