# INCOMPLETE Python module; marked fallback bodies are not recovered source
# protected exit retains an ambiguous empty else block
...
# CPython 3.13, first line 1; 46 code bytes
# 000000  RESUME 0
# 000002  NOP
# 000004  LOAD_CONST 0 (0)
# 000006  LOAD_CONST 1 (None)
# 000008  IMPORT_NAME 0 (_missing_optional_backend)
# 000010  STORE_NAME 0 (_missing_optional_backend)
# 000012  NOP
# 000014  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000016  MAKE_FUNCTION
# 000018  STORE_NAME 2 (outer)
# 000020  RETURN_CONST 1 (None)
# 000022  PUSH_EXC_INFO
# 000024  LOAD_NAME 1 (ImportError)
# 000026  CHECK_EXC_MATCH
# 000028  POP_JUMP_IF_FALSE 3 (to 38)
# 000032  POP_TOP
# 000034  POP_EXCEPT
# 000036  JUMP_BACKWARD_NO_INTERRUPT 12 (to 14)
# 000038  RERAISE 0
# 000040  COPY 3
# 000042  POP_EXCEPT
# 000044  RERAISE 1
# exception table: 12 encoded bytes (validated)
# exception bytes +0: 82 04 0b 00 8b 06 14 03 93 01 14 03
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def outer(a):
    def inner(b):
        return b + a
    return inner
