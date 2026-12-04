# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.13, first line 1; 206 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (guard)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  LOAD_NAME 1 (action)
# 000012  PUSH_NULL
# 000014  CALL 0
# 000022  POP_TOP
# 000024  LOAD_NAME 0 (guard)
# 000026  TO_BOOL
# 000034  POP_JUMP_IF_FALSE 7 (to 52)
# 000038  LOAD_NAME 2 (cleanup)
# 000040  PUSH_NULL
# 000042  CALL 0
# 000050  POP_TOP
# 000052  LOAD_CONST 0 (None)
# 000054  LOAD_CONST 0 (None)
# 000056  LOAD_CONST 0 (None)
# 000058  CALL 2
# 000066  POP_TOP
# 000068  LOAD_NAME 3 (decorate)
# 000070  PUSH_NULL
# 000072  LOAD_NAME 4 (factory)
# 000074  CALL 1
# 000082  LOAD_NAME 5 (seed)
# 000084  BUILD_TUPLE 1
# 000086  LOAD_CONST 1 (value)
# 000088  LOAD_NAME 6 (Value)
# 000090  BUILD_TUPLE 2
# 000092  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000094  MAKE_FUNCTION
# 000096  SET_FUNCTION_ATTRIBUTE 4 (annotations)
# 000098  SET_FUNCTION_ATTRIBUTE 1 (defaults)
# 000100  CALL 0
# 000108  STORE_NAME 7 (detached)
# 000110  LOAD_BUILD_CLASS
# 000112  PUSH_NULL
# 000114  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000116  MAKE_FUNCTION
# 000118  LOAD_CONST 4 (Parent)
# 000120  CALL 2
# 000128  STORE_NAME 8 (Parent)
# 000130  RETURN_CONST 0 (None)
# 000132  PUSH_EXC_INFO
# 000134  LOAD_NAME 0 (guard)
# 000136  TO_BOOL
# 000144  POP_JUMP_IF_FALSE 8 (to 164)
# 000148  LOAD_NAME 2 (cleanup)
# 000150  PUSH_NULL
# 000152  CALL 0
# 000160  POP_TOP
# 000162  RERAISE 0
# 000164  RERAISE 0
# 000166  COPY 3
# 000168  POP_EXCEPT
# 000170  RERAISE 1
# 000172  PUSH_EXC_INFO
# 000174  WITH_EXCEPT_START
# 000176  TO_BOOL
# 000184  POP_JUMP_IF_TRUE 1 (to 190)
# 000188  RERAISE 2
# 000190  POP_TOP
# 000192  POP_EXCEPT
# 000194  POP_TOP
# 000196  POP_TOP
# 000198  JUMP_BACKWARD_NO_INTERRUPT 66 (to 68)
# 000200  COPY 3
# 000202  POP_EXCEPT
# 000204  RERAISE 1
# exception table: 33 encoded bytes (validated)
# exception bytes +0: 83 01 41 16 03 85 07 41 02 02 8c 0e 41 16 03 c1
# exception bytes +16: 02 11 41 13 05 c1 13 03 41 16 03 c1 16 0a 41 24
# exception bytes +32: 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def detached(value):
    return value + 1
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Parent:
    def method(self, value=seed):
        return value + 2
