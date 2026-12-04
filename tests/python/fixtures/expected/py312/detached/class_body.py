# INCOMPLETE Python module; marked fallback bodies are not recovered source
class Handler:
    # FALLBACK code object 1; creation site recovered; body unavailable
    # protected exit retains an ambiguous empty else block
    ...
    # CPython 3.12, first line 7; 58 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_NAME 0 (__name__)
    # 000004  STORE_NAME 1 (__module__)
    # 000006  LOAD_CONST 0 (Handler)
    # 000008  STORE_NAME 2 (__qualname__)
    # 000010  NOP
    # 000012  LOAD_CONST 1 (0)
    # 000014  LOAD_CONST 2 (None)
    # 000016  IMPORT_NAME 3 (_missing_optional_backend)
    # 000018  STORE_NAME 3 (_missing_optional_backend)
    # 000020  NOP
    # 000022  LOAD_CONST 3 (<marshal kind 19, count 0>)
    # 000024  MAKE_FUNCTION 0
    # 000026  STORE_NAME 5 (good)
    # 000028  LOAD_CONST 4 (<marshal kind 19, count 0>)
    # 000030  MAKE_FUNCTION 0
    # 000032  STORE_NAME 6 (other)
    # 000034  RETURN_CONST 2 (None)
    # 000036  PUSH_EXC_INFO
    # 000038  LOAD_NAME 4 (ImportError)
    # 000040  CHECK_EXC_MATCH
    # 000042  POP_JUMP_IF_FALSE 3 (to 50)
    # 000044  POP_TOP
    # 000046  POP_EXCEPT
    # 000048  JUMP_BACKWARD 14 (to 22)
    # 000050  RERAISE 0
    # 000052  COPY 3
    # 000054  POP_EXCEPT
    # 000056  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 86 04 12 00 92 05 1a 03 99 01 1a 03
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def good(self, x):
        return x * 2
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def other(self):
        return 7
