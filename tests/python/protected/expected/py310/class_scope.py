# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.10, first line 1; 90 code bytes
# 000000  LOAD_NAME 0 (manager)
# 000002  SETUP_WITH 26 (to 56)
# 000004  POP_TOP
# 000006  SETUP_FINALLY 10 (to 28)
# 000008  LOAD_NAME 1 (ping)
# 000010  CALL_FUNCTION 0
# 000012  POP_TOP
# 000014  POP_BLOCK
# 000016  LOAD_NAME 2 (armed)
# 000018  POP_JUMP_IF_FALSE 13 (to 26)
# 000020  LOAD_NAME 3 (done)
# 000022  CALL_FUNCTION 0
# 000024  POP_TOP
# 000026  JUMP_FORWARD 7 (to 42)
# 000028  LOAD_NAME 2 (armed)
# 000030  POP_JUMP_IF_FALSE 20 (to 40)
# 000032  LOAD_NAME 3 (done)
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
# 000076  LOAD_CONST 2 (View)
# 000078  MAKE_FUNCTION 0
# 000080  LOAD_CONST 2 (View)
# 000082  CALL_FUNCTION 2
# 000084  STORE_NAME 4 (View)
# 000086  LOAD_CONST 0 (None)
# 000088  RETURN_VALUE
# FALLBACK detached definition; defaults, annotations, decorators and bases unknown
class View:
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.10, first line 10; 92 code bytes
    # 000000  LOAD_NAME 0 (__name__)
    # 000002  STORE_NAME 1 (__module__)
    # 000004  LOAD_CONST 0 (View)
    # 000006  STORE_NAME 2 (__qualname__)
    # 000008  LOAD_NAME 3 (manager)
    # 000010  SETUP_WITH 26 (to 64)
    # 000012  POP_TOP
    # 000014  SETUP_FINALLY 10 (to 36)
    # 000016  LOAD_NAME 4 (ping)
    # 000018  CALL_FUNCTION 0
    # 000020  POP_TOP
    # 000022  POP_BLOCK
    # 000024  LOAD_NAME 5 (armed)
    # 000026  POP_JUMP_IF_FALSE 17 (to 34)
    # 000028  LOAD_NAME 6 (done)
    # 000030  CALL_FUNCTION 0
    # 000032  POP_TOP
    # 000034  JUMP_FORWARD 7 (to 50)
    # 000036  LOAD_NAME 5 (armed)
    # 000038  POP_JUMP_IF_FALSE 24 (to 48)
    # 000040  LOAD_NAME 6 (done)
    # 000042  CALL_FUNCTION 0
    # 000044  POP_TOP
    # 000046  RERAISE 0
    # 000048  RERAISE 0
    # 000050  POP_BLOCK
    # 000052  LOAD_CONST 1 (None)
    # 000054  DUP_TOP
    # 000056  DUP_TOP
    # 000058  CALL_FUNCTION 3
    # 000060  POP_TOP
    # 000062  JUMP_FORWARD 8 (to 80)
    # 000064  WITH_EXCEPT_START
    # 000066  POP_JUMP_IF_TRUE 35 (to 70)
    # 000068  RERAISE 1
    # 000070  POP_TOP
    # 000072  POP_TOP
    # 000074  POP_TOP
    # 000076  POP_EXCEPT
    # 000078  POP_TOP
    # 000080  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000082  LOAD_CONST 3 (View.read)
    # 000084  MAKE_FUNCTION 0
    # 000086  STORE_NAME 7 (read)
    # 000088  LOAD_CONST 1 (None)
    # 000090  RETURN_VALUE
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def read(self):
        return self.__secret
