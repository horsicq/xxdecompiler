# INCOMPLETE Python module; marked fallback bodies are not recovered source
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 142 code bytes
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
# 000062  LOAD_BUILD_CLASS
# 000064  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000066  MAKE_FUNCTION 0
# 000068  LOAD_CONST 2 (Forward)
# 000070  CALL 2
# 000078  STORE_NAME 3 (Forward)
# 000080  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000082  MAKE_FUNCTION 0
# 000084  STORE_NAME 4 (safe)
# 000086  RETURN_CONST 0 (None)
# 000088  PUSH_EXC_INFO
# 000090  LOAD_NAME 0 (guard)
# 000092  POP_JUMP_IF_FALSE 8 (to 110)
# 000094  PUSH_NULL
# 000096  LOAD_NAME 2 (cleanup)
# 000098  CALL 0
# 000106  POP_TOP
# 000108  RERAISE 0
# 000110  RERAISE 0
# 000112  COPY 3
# 000114  POP_EXCEPT
# 000116  RERAISE 1
# 000118  PUSH_EXC_INFO
# 000120  WITH_EXCEPT_START
# 000122  POP_JUMP_IF_TRUE 1 (to 126)
# 000124  RERAISE 2
# 000126  POP_TOP
# 000128  POP_EXCEPT
# 000130  POP_TOP
# 000132  POP_TOP
# 000134  JUMP_BACKWARD 38 (to 60)
# 000136  COPY 3
# 000138  POP_EXCEPT
# 000140  RERAISE 1
# exception table: 25 encoded bytes (validated)
# exception bytes +0: 83 01 3b 03 85 07 2c 02 8c 0a 3b 03 ac 0c 38 05
# exception bytes +16: b8 03 3b 03 bb 05 41 04 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Forward:
    def expanded(self, *args, **kwargs):
        return super().__init__(*args, **kwargs)
    def explicit(self, base, *args):
        return super(base, self).send(*args)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
