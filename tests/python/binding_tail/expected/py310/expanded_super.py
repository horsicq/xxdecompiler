# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.10, first line 1; 98 code bytes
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
# 000072  LOAD_BUILD_CLASS
# 000074  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000076  LOAD_CONST 2 (Forward)
# 000078  MAKE_FUNCTION 0
# 000080  LOAD_CONST 2 (Forward)
# 000082  CALL_FUNCTION 2
# 000084  STORE_NAME 3 (Forward)
# 000086  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000088  LOAD_CONST 4 (safe)
# 000090  MAKE_FUNCTION 0
# 000092  STORE_NAME 4 (safe)
# 000094  LOAD_CONST 0 (None)
# 000096  RETURN_VALUE
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Forward:
    def expanded(self, *args, **kwargs):
        return super().__init__(*args, **kwargs)
    def explicit(self, base, *args):
        return super(base, self).send(*args)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
