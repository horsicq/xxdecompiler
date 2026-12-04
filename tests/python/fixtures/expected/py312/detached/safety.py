# INCOMPLETE Python module; marked fallback bodies are not recovered source
# opaque compiler bindings only; imports and values are not recovered source
if False:
    import _ as dependency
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
# 000060  LOAD_CONST 1 (0)
# 000062  LOAD_CONST 0 (None)
# 000064  IMPORT_NAME 3 (invented_module)
# 000066  STORE_NAME 4 (dependency)
# 000068  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000070  MAKE_FUNCTION 0
# 000072  STORE_NAME 5 (imported_call)
# 000074  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000076  MAKE_FUNCTION 0
# 000078  STORE_NAME 6 (power)
# 000080  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000082  MAKE_FUNCTION 0
# 000084  STORE_NAME 7 (parameters)
# 000086  PUSH_NULL
# 000088  LOAD_BUILD_CLASS
# 000090  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000092  MAKE_FUNCTION 0
# 000094  LOAD_CONST 6 (Opaque)
# 000096  CALL 2
# 000104  STORE_NAME 8 (Opaque)
# 000106  LOAD_CONST 7 (<marshal kind 19, count 0>)
# 000108  MAKE_FUNCTION 0
# 000110  STORE_NAME 9 (enclosing)
# 000112  LOAD_CONST 8 (<marshal kind 19, count 0>)
# 000114  MAKE_FUNCTION 0
# 000116  STORE_NAME 10 (anonymous)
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
def imported_call(value):
    return dependency.transform(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def power(value):
    return (-1) ** value
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def parameters(a, /, b, *items, key, **options):
    return a, b, items, key, options
# FALLBACK detached definition; defaults, annotations, decorators and bases unknown
class Opaque:
    # FALLBACK code object 4; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.12, first line 26; 158 code bytes
    # 000000  MAKE_CELL 0 (__class__)
    # 000002  RESUME 0
    # 000004  LOAD_NAME 0 (__name__)
    # 000006  STORE_NAME 1 (__module__)
    # 000008  LOAD_CONST 0 (Opaque)
    # 000010  STORE_NAME 2 (__qualname__)
    # 000012  LOAD_NAME 3 (guard)
    # 000014  BEFORE_WITH
    # 000016  POP_TOP
    # 000018  NOP
    # 000020  PUSH_NULL
    # 000022  LOAD_NAME 4 (action)
    # 000024  CALL 0
    # 000032  POP_TOP
    # 000034  LOAD_NAME 3 (guard)
    # 000036  POP_JUMP_IF_FALSE 8 (to 54)
    # 000038  PUSH_NULL
    # 000040  LOAD_NAME 5 (cleanup)
    # 000042  CALL 0
    # 000050  POP_TOP
    # 000052  NOP
    # 000054  LOAD_CONST 1 (None)
    # 000056  LOAD_CONST 1 (None)
    # 000058  LOAD_CONST 1 (None)
    # 000060  CALL 2
    # 000068  POP_TOP
    # 000070  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000072  MAKE_FUNCTION 0
    # 000074  STORE_NAME 6 (good)
    # 000076  LOAD_CLOSURE 0 (__class__)
    # 000078  BUILD_TUPLE 1
    # 000080  LOAD_CONST 3 (<marshal kind 19, count 0>)
    # 000082  MAKE_FUNCTION 8 (closure)
    # 000084  STORE_NAME 7 (cell)
    # 000086  LOAD_CLOSURE 0 (__class__)
    # 000088  BUILD_TUPLE 1
    # 000090  LOAD_CONST 4 (<marshal kind 19, count 0>)
    # 000092  MAKE_FUNCTION 8 (closure)
    # 000094  STORE_NAME 8 (implicit_cell)
    # 000096  LOAD_CLOSURE 0 (__class__)
    # 000098  COPY 1
    # 000100  STORE_NAME 9 (__classcell__)
    # 000102  RETURN_VALUE
    # 000104  PUSH_EXC_INFO
    # 000106  LOAD_NAME 3 (guard)
    # 000108  POP_JUMP_IF_FALSE 8 (to 126)
    # 000110  PUSH_NULL
    # 000112  LOAD_NAME 5 (cleanup)
    # 000114  CALL 0
    # 000122  POP_TOP
    # 000124  RERAISE 0
    # 000126  RERAISE 0
    # 000128  COPY 3
    # 000130  POP_EXCEPT
    # 000132  RERAISE 1
    # 000134  PUSH_EXC_INFO
    # 000136  WITH_EXCEPT_START
    # 000138  POP_JUMP_IF_TRUE 1 (to 142)
    # 000140  RERAISE 2
    # 000142  POP_TOP
    # 000144  POP_EXCEPT
    # 000146  POP_TOP
    # 000148  POP_TOP
    # 000150  JUMP_BACKWARD 41 (to 70)
    # 000152  COPY 3
    # 000154  POP_EXCEPT
    # 000156  RERAISE 1
    # exception table: 31 encoded bytes (validated)
    # exception bytes +0: 88 01 41 03 03 8a 07 34 02 91 0a 41 03 03 b4 0c
    # exception bytes +16: 41 00 05 c1 00 03 41 03 03 c1 03 05 41 0c 07
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def good(self, value):
        return self.__value + value
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def cell(self):
        return __class__
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def implicit_cell(self):
        return super()
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def enclosing(seed):
    def child(value):
        return seed + value
    return child
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
(lambda value: value + 2)
