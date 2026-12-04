# INCOMPLETE Python module; marked fallback bodies are not recovered source
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 146 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (replacement)
# 000004  STORE_NAME 1 (super)
# 000006  LOAD_NAME 2 (guard)
# 000008  BEFORE_WITH
# 000010  POP_TOP
# 000012  NOP
# 000014  PUSH_NULL
# 000016  LOAD_NAME 3 (action)
# 000018  CALL 0
# 000026  POP_TOP
# 000028  LOAD_NAME 2 (guard)
# 000030  POP_JUMP_IF_FALSE 8 (to 48)
# 000032  PUSH_NULL
# 000034  LOAD_NAME 4 (cleanup)
# 000036  CALL 0
# 000044  POP_TOP
# 000046  NOP
# 000048  LOAD_CONST 0 (None)
# 000050  LOAD_CONST 0 (None)
# 000052  LOAD_CONST 0 (None)
# 000054  CALL 2
# 000062  POP_TOP
# 000064  PUSH_NULL
# 000066  LOAD_BUILD_CLASS
# 000068  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000070  MAKE_FUNCTION 0
# 000072  LOAD_CONST 2 (Forward)
# 000074  CALL 2
# 000082  STORE_NAME 5 (Forward)
# 000084  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000086  MAKE_FUNCTION 0
# 000088  STORE_NAME 6 (safe)
# 000090  RETURN_CONST 0 (None)
# 000092  PUSH_EXC_INFO
# 000094  LOAD_NAME 2 (guard)
# 000096  POP_JUMP_IF_FALSE 8 (to 114)
# 000098  PUSH_NULL
# 000100  LOAD_NAME 4 (cleanup)
# 000102  CALL 0
# 000110  POP_TOP
# 000112  RERAISE 0
# 000114  RERAISE 0
# 000116  COPY 3
# 000118  POP_EXCEPT
# 000120  RERAISE 1
# 000122  PUSH_EXC_INFO
# 000124  WITH_EXCEPT_START
# 000126  POP_JUMP_IF_TRUE 1 (to 130)
# 000128  RERAISE 2
# 000130  POP_TOP
# 000132  POP_EXCEPT
# 000134  POP_TOP
# 000136  POP_TOP
# 000138  JUMP_BACKWARD 38 (to 64)
# 000140  COPY 3
# 000142  POP_EXCEPT
# 000144  RERAISE 1
# exception table: 25 encoded bytes (validated)
# exception bytes +0: 85 01 3d 03 87 07 2e 02 8e 0a 3d 03 ae 0c 3a 05
# exception bytes +16: ba 03 3d 03 bd 05 41 06 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Forward:
    def explicit(self, base, *args, **kwargs):
        return (None or super(base, self)).send(*args, **kwargs)
    def implicit(self, value):
        return (None or super()).send(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
