# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.13, first line 1; 170 code bytes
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
# 000068  LOAD_BUILD_CLASS
# 000070  PUSH_NULL
# 000072  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000074  MAKE_FUNCTION
# 000076  LOAD_CONST 2 (Forward)
# 000078  CALL 2
# 000086  STORE_NAME 3 (Forward)
# 000088  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000090  MAKE_FUNCTION
# 000092  STORE_NAME 4 (safe)
# 000094  RETURN_CONST 0 (None)
# 000096  PUSH_EXC_INFO
# 000098  LOAD_NAME 0 (guard)
# 000100  TO_BOOL
# 000108  POP_JUMP_IF_FALSE 8 (to 128)
# 000112  LOAD_NAME 2 (cleanup)
# 000114  PUSH_NULL
# 000116  CALL 0
# 000124  POP_TOP
# 000126  RERAISE 0
# 000128  RERAISE 0
# 000130  COPY 3
# 000132  POP_EXCEPT
# 000134  RERAISE 1
# 000136  PUSH_EXC_INFO
# 000138  WITH_EXCEPT_START
# 000140  TO_BOOL
# 000148  POP_JUMP_IF_TRUE 1 (to 154)
# 000152  RERAISE 2
# 000154  POP_TOP
# 000156  POP_EXCEPT
# 000158  POP_TOP
# 000160  POP_TOP
# 000162  JUMP_BACKWARD_NO_INTERRUPT 48 (to 68)
# 000164  COPY 3
# 000166  POP_EXCEPT
# 000168  RERAISE 1
# exception table: 31 encoded bytes (validated)
# exception bytes +0: 83 01 41 04 03 85 07 30 02 8c 0e 41 04 03 b0 11
# exception bytes +16: 41 01 05 c1 01 03 41 04 03 c1 04 0a 41 12 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Forward:
    def expanded(self, *args, **kwargs):
        return super().__init__(*args, **kwargs)
    def explicit(self, base, *args):
        return super(base, self).send(*args)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
