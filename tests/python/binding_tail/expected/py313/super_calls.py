# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.13, first line 1; 174 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (replacement)
# 000004  STORE_NAME 1 (super)
# 000006  LOAD_NAME 2 (guard)
# 000008  BEFORE_WITH
# 000010  POP_TOP
# 000012  NOP
# 000014  LOAD_NAME 3 (action)
# 000016  PUSH_NULL
# 000018  CALL 0
# 000026  POP_TOP
# 000028  LOAD_NAME 2 (guard)
# 000030  TO_BOOL
# 000038  POP_JUMP_IF_FALSE 7 (to 56)
# 000042  LOAD_NAME 4 (cleanup)
# 000044  PUSH_NULL
# 000046  CALL 0
# 000054  POP_TOP
# 000056  LOAD_CONST 0 (None)
# 000058  LOAD_CONST 0 (None)
# 000060  LOAD_CONST 0 (None)
# 000062  CALL 2
# 000070  POP_TOP
# 000072  LOAD_BUILD_CLASS
# 000074  PUSH_NULL
# 000076  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000078  MAKE_FUNCTION
# 000080  LOAD_CONST 2 (Forward)
# 000082  CALL 2
# 000090  STORE_NAME 5 (Forward)
# 000092  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000094  MAKE_FUNCTION
# 000096  STORE_NAME 6 (safe)
# 000098  RETURN_CONST 0 (None)
# 000100  PUSH_EXC_INFO
# 000102  LOAD_NAME 2 (guard)
# 000104  TO_BOOL
# 000112  POP_JUMP_IF_FALSE 8 (to 132)
# 000116  LOAD_NAME 4 (cleanup)
# 000118  PUSH_NULL
# 000120  CALL 0
# 000128  POP_TOP
# 000130  RERAISE 0
# 000132  RERAISE 0
# 000134  COPY 3
# 000136  POP_EXCEPT
# 000138  RERAISE 1
# 000140  PUSH_EXC_INFO
# 000142  WITH_EXCEPT_START
# 000144  TO_BOOL
# 000152  POP_JUMP_IF_TRUE 1 (to 158)
# 000156  RERAISE 2
# 000158  POP_TOP
# 000160  POP_EXCEPT
# 000162  POP_TOP
# 000164  POP_TOP
# 000166  JUMP_BACKWARD_NO_INTERRUPT 48 (to 72)
# 000168  COPY 3
# 000170  POP_EXCEPT
# 000172  RERAISE 1
# exception table: 31 encoded bytes (validated)
# exception bytes +0: 85 01 41 06 03 87 07 32 02 8e 0e 41 06 03 b2 11
# exception bytes +16: 41 03 05 c1 03 03 41 06 03 c1 06 0a 41 14 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Forward:
    def explicit(self, base, *args, **kwargs):
        return (None or super(base, self)).send(*args, **kwargs)
    def implicit(self, value):
        return (None or super()).send(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
