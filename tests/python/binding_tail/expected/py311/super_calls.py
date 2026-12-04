# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.11, first line 1; 178 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (replacement)
# 000004  STORE_NAME 1 (super)
# 000006  LOAD_NAME 2 (guard)
# 000008  BEFORE_WITH
# 000010  POP_TOP
# 000012  NOP
# 000014  PUSH_NULL
# 000016  LOAD_NAME 3 (action)
# 000018  PRECALL 0
# 000022  CALL 0
# 000032  POP_TOP
# 000034  LOAD_NAME 2 (guard)
# 000036  POP_JUMP_FORWARD_IF_FALSE 10 (to 58)
# 000038  PUSH_NULL
# 000040  LOAD_NAME 4 (cleanup)
# 000042  PRECALL 0
# 000046  CALL 0
# 000056  POP_TOP
# 000058  JUMP_FORWARD 18 (to 96)
# 000060  PUSH_EXC_INFO
# 000062  LOAD_NAME 2 (guard)
# 000064  POP_JUMP_FORWARD_IF_FALSE 11 (to 88)
# 000066  PUSH_NULL
# 000068  LOAD_NAME 4 (cleanup)
# 000070  PRECALL 0
# 000074  CALL 0
# 000084  POP_TOP
# 000086  RERAISE 0
# 000088  RERAISE 0
# 000090  COPY 3
# 000092  POP_EXCEPT
# 000094  RERAISE 1
# 000096  LOAD_CONST 0 (None)
# 000098  LOAD_CONST 0 (None)
# 000100  LOAD_CONST 0 (None)
# 000102  PRECALL 2
# 000106  CALL 2
# 000116  POP_TOP
# 000118  JUMP_FORWARD 11 (to 142)
# 000120  PUSH_EXC_INFO
# 000122  WITH_EXCEPT_START
# 000124  POP_JUMP_FORWARD_IF_TRUE 4 (to 134)
# 000126  RERAISE 2
# 000128  COPY 3
# 000130  POP_EXCEPT
# 000132  RERAISE 1
# 000134  POP_TOP
# 000136  POP_EXCEPT
# 000138  POP_TOP
# 000140  POP_TOP
# 000142  PUSH_NULL
# 000144  LOAD_BUILD_CLASS
# 000146  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000148  MAKE_FUNCTION 0
# 000150  LOAD_CONST 2 (Forward)
# 000152  PRECALL 2
# 000156  CALL 2
# 000166  STORE_NAME 5 (Forward)
# 000168  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000170  MAKE_FUNCTION 0
# 000172  STORE_NAME 6 (safe)
# 000174  LOAD_CONST 0 (None)
# 000176  RETURN_VALUE
# exception table: 31 encoded bytes (validated)
# exception bytes +0: 85 01 3c 03 87 0a 1e 02 91 0d 3c 03 9e 0f 2d 05
# exception bytes +16: ad 03 3c 03 bc 04 41 00 07 c1 03 01 41 00 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Forward:
    def explicit(self, base, *args, **kwargs):
        return super(base, self).send(*args, **kwargs)
    def implicit(self, value):
        return super().send(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
