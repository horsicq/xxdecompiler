# INCOMPLETE Python module; marked fallback bodies are not recovered source
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 136 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (manager)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  PUSH_NULL
# 000012  LOAD_NAME 1 (ping)
# 000014  CALL 0
# 000022  POP_TOP
# 000024  LOAD_NAME 2 (armed)
# 000026  POP_JUMP_IF_FALSE 8 (to 44)
# 000028  PUSH_NULL
# 000030  LOAD_NAME 3 (done)
# 000032  CALL 0
# 000040  POP_TOP
# 000042  NOP
# 000044  LOAD_CONST 0 (None)
# 000046  LOAD_CONST 0 (None)
# 000048  LOAD_CONST 0 (None)
# 000050  CALL 2
# 000058  POP_TOP
# 000060  PUSH_NULL
# 000062  LOAD_BUILD_CLASS
# 000064  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000066  MAKE_FUNCTION 0
# 000068  LOAD_CONST 2 (View)
# 000070  CALL 2
# 000078  STORE_NAME 4 (View)
# 000080  RETURN_CONST 0 (None)
# 000082  PUSH_EXC_INFO
# 000084  LOAD_NAME 2 (armed)
# 000086  POP_JUMP_IF_FALSE 8 (to 104)
# 000088  PUSH_NULL
# 000090  LOAD_NAME 3 (done)
# 000092  CALL 0
# 000100  POP_TOP
# 000102  RERAISE 0
# 000104  RERAISE 0
# 000106  COPY 3
# 000108  POP_EXCEPT
# 000110  RERAISE 1
# 000112  PUSH_EXC_INFO
# 000114  WITH_EXCEPT_START
# 000116  POP_JUMP_IF_TRUE 1 (to 120)
# 000118  RERAISE 2
# 000120  POP_TOP
# 000122  POP_EXCEPT
# 000124  POP_TOP
# 000126  POP_TOP
# 000128  JUMP_BACKWARD 35 (to 60)
# 000130  COPY 3
# 000132  POP_EXCEPT
# 000134  RERAISE 1
# exception table: 25 encoded bytes (validated)
# exception bytes +0: 83 01 38 03 85 07 29 02 8c 0a 38 03 a9 0c 35 05
# exception bytes +16: b5 03 38 03 b8 05 41 01 07
# FALLBACK detached definition; defaults, annotations, decorators and bases unknown
class View:
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.12, first line 10; 136 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_NAME 0 (__name__)
    # 000004  STORE_NAME 1 (__module__)
    # 000006  LOAD_CONST 0 (View)
    # 000008  STORE_NAME 2 (__qualname__)
    # 000010  LOAD_NAME 3 (manager)
    # 000012  BEFORE_WITH
    # 000014  POP_TOP
    # 000016  NOP
    # 000018  PUSH_NULL
    # 000020  LOAD_NAME 4 (ping)
    # 000022  CALL 0
    # 000030  POP_TOP
    # 000032  LOAD_NAME 5 (armed)
    # 000034  POP_JUMP_IF_FALSE 8 (to 52)
    # 000036  PUSH_NULL
    # 000038  LOAD_NAME 6 (done)
    # 000040  CALL 0
    # 000048  POP_TOP
    # 000050  NOP
    # 000052  LOAD_CONST 1 (None)
    # 000054  LOAD_CONST 1 (None)
    # 000056  LOAD_CONST 1 (None)
    # 000058  CALL 2
    # 000066  POP_TOP
    # 000068  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000070  MAKE_FUNCTION 0
    # 000072  STORE_NAME 7 (read)
    # 000074  RETURN_CONST 1 (None)
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_NAME 5 (armed)
    # 000080  POP_JUMP_IF_FALSE 8 (to 98)
    # 000082  PUSH_NULL
    # 000084  LOAD_NAME 6 (done)
    # 000086  CALL 0
    # 000094  POP_TOP
    # 000096  RERAISE 0
    # 000098  RERAISE 0
    # 000100  COPY 3
    # 000102  POP_EXCEPT
    # 000104  RERAISE 1
    # 000106  PUSH_EXC_INFO
    # 000108  WITH_EXCEPT_START
    # 000110  POP_JUMP_IF_TRUE 1 (to 114)
    # 000112  RERAISE 2
    # 000114  POP_TOP
    # 000116  POP_EXCEPT
    # 000118  POP_TOP
    # 000120  POP_TOP
    # 000122  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000124  MAKE_FUNCTION 0
    # 000126  STORE_NAME 7 (read)
    # 000128  RETURN_CONST 1 (None)
    # 000130  COPY 3
    # 000132  POP_EXCEPT
    # 000134  RERAISE 1
    # exception table: 25 encoded bytes (validated)
    # exception bytes +0: 87 01 35 03 89 07 26 02 90 0a 35 03 a6 0c 32 05
    # exception bytes +16: b2 03 35 03 b5 05 41 01 07
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def read(self):
        return self.__secret
