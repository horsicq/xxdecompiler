# INCOMPLETE Python module; marked fallback bodies are not recovered source
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 174 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (guard)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  PUSH_NULL
# 000012  LOAD_NAME 1 (action)
# 000014  CALL 0
# 000022  POP_TOP
# 000024  LOAD_NAME 0 (guard)
# 000026  POP_JUMP_IF_FALSE 8 (to 44)
# 000028  PUSH_NULL
# 000030  LOAD_NAME 2 (cleanup)
# 000032  CALL 0
# 000040  POP_TOP
# 000042  NOP
# 000044  LOAD_CONST 0 (None)
# 000046  LOAD_CONST 0 (None)
# 000048  LOAD_CONST 0 (None)
# 000050  CALL 2
# 000058  POP_TOP
# 000060  PUSH_NULL
# 000062  LOAD_NAME 3 (decorate)
# 000064  LOAD_NAME 4 (factory)
# 000066  CALL 1
# 000074  LOAD_NAME 5 (seed)
# 000076  BUILD_TUPLE 1
# 000078  LOAD_CONST 1 (value)
# 000080  LOAD_NAME 6 (Value)
# 000082  BUILD_TUPLE 2
# 000084  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000086  MAKE_FUNCTION 5 (defaults, annotations)
# 000088  CALL 0
# 000096  STORE_NAME 7 (detached)
# 000098  PUSH_NULL
# 000100  LOAD_BUILD_CLASS
# 000102  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000104  MAKE_FUNCTION 0
# 000106  LOAD_CONST 4 (Parent)
# 000108  CALL 2
# 000116  STORE_NAME 8 (Parent)
# 000118  RETURN_CONST 0 (None)
# 000120  PUSH_EXC_INFO
# 000122  LOAD_NAME 0 (guard)
# 000124  POP_JUMP_IF_FALSE 8 (to 142)
# 000126  PUSH_NULL
# 000128  LOAD_NAME 2 (cleanup)
# 000130  CALL 0
# 000138  POP_TOP
# 000140  RERAISE 0
# 000142  RERAISE 0
# 000144  COPY 3
# 000146  POP_EXCEPT
# 000148  RERAISE 1
# 000150  PUSH_EXC_INFO
# 000152  WITH_EXCEPT_START
# 000154  POP_JUMP_IF_TRUE 1 (to 158)
# 000156  RERAISE 2
# 000158  POP_TOP
# 000160  POP_EXCEPT
# 000162  POP_TOP
# 000164  POP_TOP
# 000166  JUMP_BACKWARD 54 (to 60)
# 000168  COPY 3
# 000170  POP_EXCEPT
# 000172  RERAISE 1
# exception table: 31 encoded bytes (validated)
# exception bytes +0: 83 01 41 0b 03 85 07 3c 02 8c 0a 41 0b 03 bc 0c
# exception bytes +16: 41 08 05 c1 08 03 41 0b 03 c1 0b 05 41 14 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def detached(value):
    return value + 1
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Parent:
    def method(self, value=seed):
        return value + 2
