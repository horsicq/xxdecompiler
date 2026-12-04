# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.11, first line 1; 168 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (manager)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  PUSH_NULL
# 000012  LOAD_NAME 1 (ping)
# 000014  PRECALL 0
# 000018  CALL 0
# 000028  POP_TOP
# 000030  LOAD_NAME 2 (armed)
# 000032  POP_JUMP_FORWARD_IF_FALSE 10 (to 54)
# 000034  PUSH_NULL
# 000036  LOAD_NAME 3 (done)
# 000038  PRECALL 0
# 000042  CALL 0
# 000052  POP_TOP
# 000054  JUMP_FORWARD 18 (to 92)
# 000056  PUSH_EXC_INFO
# 000058  LOAD_NAME 2 (armed)
# 000060  POP_JUMP_FORWARD_IF_FALSE 11 (to 84)
# 000062  PUSH_NULL
# 000064  LOAD_NAME 3 (done)
# 000066  PRECALL 0
# 000070  CALL 0
# 000080  POP_TOP
# 000082  RERAISE 0
# 000084  RERAISE 0
# 000086  COPY 3
# 000088  POP_EXCEPT
# 000090  RERAISE 1
# 000092  LOAD_CONST 0 (None)
# 000094  LOAD_CONST 0 (None)
# 000096  LOAD_CONST 0 (None)
# 000098  PRECALL 2
# 000102  CALL 2
# 000112  POP_TOP
# 000114  JUMP_FORWARD 11 (to 138)
# 000116  PUSH_EXC_INFO
# 000118  WITH_EXCEPT_START
# 000120  POP_JUMP_FORWARD_IF_TRUE 4 (to 130)
# 000122  RERAISE 2
# 000124  COPY 3
# 000126  POP_EXCEPT
# 000128  RERAISE 1
# 000130  POP_TOP
# 000132  POP_EXCEPT
# 000134  POP_TOP
# 000136  POP_TOP
# 000138  PUSH_NULL
# 000140  LOAD_BUILD_CLASS
# 000142  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000144  MAKE_FUNCTION 0
# 000146  LOAD_CONST 2 (View)
# 000148  PRECALL 2
# 000152  CALL 2
# 000162  STORE_NAME 4 (View)
# 000164  LOAD_CONST 0 (None)
# 000166  RETURN_VALUE
# exception table: 29 encoded bytes (validated)
# exception bytes +0: 83 01 3a 03 85 0a 1c 02 8f 0d 3a 03 9c 0f 2b 05
# exception bytes +16: ab 03 3a 03 ba 04 3e 07 c1 01 01 3e 07
# FALLBACK detached definition; defaults, annotations, decorators and bases unknown
class View:
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.11, first line 10; 156 code bytes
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
    # 000022  PRECALL 0
    # 000026  CALL 0
    # 000036  POP_TOP
    # 000038  LOAD_NAME 5 (armed)
    # 000040  POP_JUMP_FORWARD_IF_FALSE 10 (to 62)
    # 000042  PUSH_NULL
    # 000044  LOAD_NAME 6 (done)
    # 000046  PRECALL 0
    # 000050  CALL 0
    # 000060  POP_TOP
    # 000062  JUMP_FORWARD 18 (to 100)
    # 000064  PUSH_EXC_INFO
    # 000066  LOAD_NAME 5 (armed)
    # 000068  POP_JUMP_FORWARD_IF_FALSE 11 (to 92)
    # 000070  PUSH_NULL
    # 000072  LOAD_NAME 6 (done)
    # 000074  PRECALL 0
    # 000078  CALL 0
    # 000088  POP_TOP
    # 000090  RERAISE 0
    # 000092  RERAISE 0
    # 000094  COPY 3
    # 000096  POP_EXCEPT
    # 000098  RERAISE 1
    # 000100  LOAD_CONST 1 (None)
    # 000102  LOAD_CONST 1 (None)
    # 000104  LOAD_CONST 1 (None)
    # 000106  PRECALL 2
    # 000110  CALL 2
    # 000120  POP_TOP
    # 000122  JUMP_FORWARD 11 (to 146)
    # 000124  PUSH_EXC_INFO
    # 000126  WITH_EXCEPT_START
    # 000128  POP_JUMP_FORWARD_IF_TRUE 4 (to 138)
    # 000130  RERAISE 2
    # 000132  COPY 3
    # 000134  POP_EXCEPT
    # 000136  RERAISE 1
    # 000138  POP_TOP
    # 000140  POP_EXCEPT
    # 000142  POP_TOP
    # 000144  POP_TOP
    # 000146  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000148  MAKE_FUNCTION 0
    # 000150  STORE_NAME 7 (read)
    # 000152  LOAD_CONST 1 (None)
    # 000154  RETURN_VALUE
    # exception table: 31 encoded bytes (validated)
    # exception bytes +0: 87 01 3e 03 89 0a 20 02 93 0d 3e 03 a0 0f 2f 05
    # exception bytes +16: af 03 3e 03 be 04 41 02 07 c1 05 01 41 02 07
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def read(self):
        return self.__secret
