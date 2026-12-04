# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.13, first line 1; 164 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (manager)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  LOAD_NAME 1 (ping)
# 000012  PUSH_NULL
# 000014  CALL 0
# 000022  POP_TOP
# 000024  LOAD_NAME 2 (armed)
# 000026  TO_BOOL
# 000034  POP_JUMP_IF_FALSE 7 (to 52)
# 000038  LOAD_NAME 3 (done)
# 000040  PUSH_NULL
# 000042  CALL 0
# 000050  POP_TOP
# 000052  LOAD_CONST 0 (None)
# 000054  LOAD_CONST 0 (None)
# 000056  LOAD_CONST 0 (None)
# 000058  CALL 2
# 000066  POP_TOP
# 000068  LOAD_BUILD_CLASS
# 000070  PUSH_NULL
# 000072  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000074  MAKE_FUNCTION
# 000076  LOAD_CONST 2 (View)
# 000078  CALL 2
# 000086  STORE_NAME 4 (View)
# 000088  RETURN_CONST 0 (None)
# 000090  PUSH_EXC_INFO
# 000092  LOAD_NAME 2 (armed)
# 000094  TO_BOOL
# 000102  POP_JUMP_IF_FALSE 8 (to 122)
# 000106  LOAD_NAME 3 (done)
# 000108  PUSH_NULL
# 000110  CALL 0
# 000118  POP_TOP
# 000120  RERAISE 0
# 000122  RERAISE 0
# 000124  COPY 3
# 000126  POP_EXCEPT
# 000128  RERAISE 1
# 000130  PUSH_EXC_INFO
# 000132  WITH_EXCEPT_START
# 000134  TO_BOOL
# 000142  POP_JUMP_IF_TRUE 1 (to 148)
# 000146  RERAISE 2
# 000148  POP_TOP
# 000150  POP_EXCEPT
# 000152  POP_TOP
# 000154  POP_TOP
# 000156  JUMP_BACKWARD_NO_INTERRUPT 45 (to 68)
# 000158  COPY 3
# 000160  POP_EXCEPT
# 000162  RERAISE 1
# exception table: 29 encoded bytes (validated)
# exception bytes +0: 83 01 41 01 03 85 07 2d 02 8c 0e 41 01 03 ad 11
# exception bytes +16: 3e 05 be 03 41 01 03 c1 01 0a 41 0f 07
# FALLBACK detached definition; defaults, annotations, decorators and bases unknown
class View:
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.13, first line 10; 166 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_NAME 0 (__name__)
    # 000004  STORE_NAME 1 (__module__)
    # 000006  LOAD_CONST 0 (View)
    # 000008  STORE_NAME 2 (__qualname__)
    # 000010  LOAD_CONST 1 (10)
    # 000012  STORE_NAME 3 (__firstlineno__)
    # 000014  LOAD_NAME 4 (manager)
    # 000016  BEFORE_WITH
    # 000018  POP_TOP
    # 000020  NOP
    # 000022  LOAD_NAME 5 (ping)
    # 000024  PUSH_NULL
    # 000026  CALL 0
    # 000034  POP_TOP
    # 000036  LOAD_NAME 6 (armed)
    # 000038  TO_BOOL
    # 000046  POP_JUMP_IF_FALSE 7 (to 64)
    # 000050  LOAD_NAME 7 (done)
    # 000052  PUSH_NULL
    # 000054  CALL 0
    # 000062  POP_TOP
    # 000064  LOAD_CONST 2 (None)
    # 000066  LOAD_CONST 2 (None)
    # 000068  LOAD_CONST 2 (None)
    # 000070  CALL 2
    # 000078  POP_TOP
    # 000080  LOAD_CONST 3 (<marshal kind 19, count 0>)
    # 000082  MAKE_FUNCTION
    # 000084  STORE_NAME 8 (read)
    # 000086  LOAD_CONST 4 (<marshal kind 14, count 0>)
    # 000088  STORE_NAME 9 (__static_attributes__)
    # 000090  RETURN_CONST 2 (None)
    # 000092  PUSH_EXC_INFO
    # 000094  LOAD_NAME 6 (armed)
    # 000096  TO_BOOL
    # 000104  POP_JUMP_IF_FALSE 8 (to 124)
    # 000108  LOAD_NAME 7 (done)
    # 000110  PUSH_NULL
    # 000112  CALL 0
    # 000120  POP_TOP
    # 000122  RERAISE 0
    # 000124  RERAISE 0
    # 000126  COPY 3
    # 000128  POP_EXCEPT
    # 000130  RERAISE 1
    # 000132  PUSH_EXC_INFO
    # 000134  WITH_EXCEPT_START
    # 000136  TO_BOOL
    # 000144  POP_JUMP_IF_TRUE 1 (to 150)
    # 000148  RERAISE 2
    # 000150  POP_TOP
    # 000152  POP_EXCEPT
    # 000154  POP_TOP
    # 000156  POP_TOP
    # 000158  JUMP_BACKWARD_NO_INTERRUPT 40 (to 80)
    # 000160  COPY 3
    # 000162  POP_EXCEPT
    # 000164  RERAISE 1
    # exception table: 29 encoded bytes (validated)
    # exception bytes +0: 89 01 41 02 03 8b 07 2e 02 92 0e 41 02 03 ae 11
    # exception bytes +16: 3f 05 bf 03 41 02 03 c1 02 0a 41 10 07
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def read(self):
        return self.__secret
