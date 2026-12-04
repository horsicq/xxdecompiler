# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.11, first line 1; 218 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (guard)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  PUSH_NULL
# 000012  LOAD_NAME 1 (action)
# 000014  PRECALL 0
# 000018  CALL 0
# 000028  POP_TOP
# 000030  LOAD_NAME 0 (guard)
# 000032  POP_JUMP_FORWARD_IF_FALSE 10 (to 54)
# 000034  PUSH_NULL
# 000036  LOAD_NAME 2 (cleanup)
# 000038  PRECALL 0
# 000042  CALL 0
# 000052  POP_TOP
# 000054  JUMP_FORWARD 18 (to 92)
# 000056  PUSH_EXC_INFO
# 000058  LOAD_NAME 0 (guard)
# 000060  POP_JUMP_FORWARD_IF_FALSE 11 (to 84)
# 000062  PUSH_NULL
# 000064  LOAD_NAME 2 (cleanup)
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
# 000140  LOAD_NAME 3 (decorate)
# 000142  LOAD_NAME 4 (factory)
# 000144  PRECALL 1
# 000148  CALL 1
# 000158  LOAD_NAME 5 (seed)
# 000160  BUILD_TUPLE 1
# 000162  LOAD_CONST 1 (value)
# 000164  LOAD_NAME 6 (Value)
# 000166  BUILD_TUPLE 2
# 000168  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000170  MAKE_FUNCTION 5 (defaults, annotations)
# 000172  PRECALL 0
# 000176  CALL 0
# 000186  STORE_NAME 7 (detached)
# 000188  PUSH_NULL
# 000190  LOAD_BUILD_CLASS
# 000192  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000194  MAKE_FUNCTION 0
# 000196  LOAD_CONST 4 (Parent)
# 000198  PRECALL 2
# 000202  CALL 2
# 000212  STORE_NAME 8 (Parent)
# 000214  LOAD_CONST 0 (None)
# 000216  RETURN_VALUE
# exception table: 29 encoded bytes (validated)
# exception bytes +0: 83 01 3a 03 85 0a 1c 02 8f 0d 3a 03 9c 0f 2b 05
# exception bytes +16: ab 03 3a 03 ba 04 3e 07 c1 01 01 3e 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def detached(value):
    return value + 1
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Parent:
    def method(self, value=seed):
        return value + 2
