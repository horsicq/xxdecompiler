# INCOMPLETE Python module; marked fallback bodies are not recovered source
class Handler:
    # FALLBACK code object 1; creation site recovered; body unavailable
    # protected exit retains an ambiguous empty else block
    ...
    # CPython 3.13, first line 7; 68 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_NAME 0 (__name__)
    # 000004  STORE_NAME 1 (__module__)
    # 000006  LOAD_CONST 0 (Handler)
    # 000008  STORE_NAME 2 (__qualname__)
    # 000010  LOAD_CONST 1 (7)
    # 000012  STORE_NAME 3 (__firstlineno__)
    # 000014  NOP
    # 000016  LOAD_CONST 2 (0)
    # 000018  LOAD_CONST 3 (None)
    # 000020  IMPORT_NAME 4 (_missing_optional_backend)
    # 000022  STORE_NAME 4 (_missing_optional_backend)
    # 000024  NOP
    # 000026  LOAD_CONST 4 (<marshal kind 19, count 0>)
    # 000028  MAKE_FUNCTION
    # 000030  STORE_NAME 6 (good)
    # 000032  LOAD_CONST 5 (<marshal kind 19, count 0>)
    # 000034  MAKE_FUNCTION
    # 000036  STORE_NAME 7 (other)
    # 000038  LOAD_CONST 6 (<marshal kind 14, count 0>)
    # 000040  STORE_NAME 8 (__static_attributes__)
    # 000042  RETURN_CONST 3 (None)
    # 000044  PUSH_EXC_INFO
    # 000046  LOAD_NAME 5 (ImportError)
    # 000048  CHECK_EXC_MATCH
    # 000050  POP_JUMP_IF_FALSE 3 (to 60)
    # 000054  POP_TOP
    # 000056  POP_EXCEPT
    # 000058  JUMP_BACKWARD_NO_INTERRUPT 17 (to 26)
    # 000060  RERAISE 0
    # 000062  COPY 3
    # 000064  POP_EXCEPT
    # 000066  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 88 04 16 00 96 06 1f 03 9e 01 1f 03
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def good(self, x):
        return x * 2
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def other(self):
        return 7
