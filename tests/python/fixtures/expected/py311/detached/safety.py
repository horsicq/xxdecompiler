# INCOMPLETE Python module; marked fallback bodies are not recovered source
# opaque compiler bindings only; imports and values are not recovered source
if False:
    import _ as dependency
# source traversal would change name/local/constant table order
...
# CPython 3.11, first line 1; 206 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (guard)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  PUSH_NULL
# 000012  LOAD_NAME 1 (action)
# 000014  PRECALL 0
# 000018  CALL 0
# 000028  POP_TOP
# 000030  LOAD_NAME 0 (guard)
# 000032  POP_JUMP_FORWARD_IF_FALSE 10 (to 54)
# 000034  PUSH_NULL
# 000036  LOAD_NAME 2 (cleanup)
# 000038  PRECALL 0
# 000042  CALL 0
# 000052  POP_TOP
# 000054  JUMP_FORWARD 18 (to 92)
# 000056  PUSH_EXC_INFO
# 000058  LOAD_NAME 0 (guard)
# 000060  POP_JUMP_FORWARD_IF_FALSE 11 (to 84)
# 000062  PUSH_NULL
# 000064  LOAD_NAME 2 (cleanup)
# 000066  PRECALL 0
# 000070  CALL 0
# 000080  POP_TOP
# 000082  RERAISE 0
# 000084  RERAISE 0
# 000086  COPY 3
# 000088  POP_EXCEPT
# 000090  RERAISE 1
# 000092  LOAD_CONST 0 (None)
# 000094  LOAD_CONST 0 (None)
# 000096  LOAD_CONST 0 (None)
# 000098  PRECALL 2
# 000102  CALL 2
# 000112  POP_TOP
# 000114  JUMP_FORWARD 11 (to 138)
# 000116  PUSH_EXC_INFO
# 000118  WITH_EXCEPT_START
# 000120  POP_JUMP_FORWARD_IF_TRUE 4 (to 130)
# 000122  RERAISE 2
# 000124  COPY 3
# 000126  POP_EXCEPT
# 000128  RERAISE 1
# 000130  POP_TOP
# 000132  POP_EXCEPT
# 000134  POP_TOP
# 000136  POP_TOP
# 000138  LOAD_CONST 1 (0)
# 000140  LOAD_CONST 0 (None)
# 000142  IMPORT_NAME 3 (invented_module)
# 000144  STORE_NAME 4 (dependency)
# 000146  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000148  MAKE_FUNCTION 0
# 000150  STORE_NAME 5 (imported_call)
# 000152  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000154  MAKE_FUNCTION 0
# 000156  STORE_NAME 6 (power)
# 000158  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000160  MAKE_FUNCTION 0
# 000162  STORE_NAME 7 (parameters)
# 000164  PUSH_NULL
# 000166  LOAD_BUILD_CLASS
# 000168  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000170  MAKE_FUNCTION 0
# 000172  LOAD_CONST 6 (Opaque)
# 000174  PRECALL 2
# 000178  CALL 2
# 000188  STORE_NAME 8 (Opaque)
# 000190  LOAD_CONST 7 (<marshal kind 19, count 0>)
# 000192  MAKE_FUNCTION 0
# 000194  STORE_NAME 9 (enclosing)
# 000196  LOAD_CONST 8 (<marshal kind 19, count 0>)
# 000198  MAKE_FUNCTION 0
# 000200  STORE_NAME 10 (anonymous)
# 000202  LOAD_CONST 0 (None)
# 000204  RETURN_VALUE
# exception table: 29 encoded bytes (validated)
# exception bytes +0: 83 01 3a 03 85 0a 1c 02 8f 0d 3a 03 9c 0f 2b 05
# exception bytes +16: ab 03 3a 03 ba 04 3e 07 c1 01 01 3e 07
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
    # CPython 3.11, first line 26; 182 code bytes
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
    # 000024  PRECALL 0
    # 000028  CALL 0
    # 000038  POP_TOP
    # 000040  LOAD_NAME 3 (guard)
    # 000042  POP_JUMP_FORWARD_IF_FALSE 10 (to 64)
    # 000044  PUSH_NULL
    # 000046  LOAD_NAME 5 (cleanup)
    # 000048  PRECALL 0
    # 000052  CALL 0
    # 000062  POP_TOP
    # 000064  JUMP_FORWARD 18 (to 102)
    # 000066  PUSH_EXC_INFO
    # 000068  LOAD_NAME 3 (guard)
    # 000070  POP_JUMP_FORWARD_IF_FALSE 11 (to 94)
    # 000072  PUSH_NULL
    # 000074  LOAD_NAME 5 (cleanup)
    # 000076  PRECALL 0
    # 000080  CALL 0
    # 000090  POP_TOP
    # 000092  RERAISE 0
    # 000094  RERAISE 0
    # 000096  COPY 3
    # 000098  POP_EXCEPT
    # 000100  RERAISE 1
    # 000102  LOAD_CONST 1 (None)
    # 000104  LOAD_CONST 1 (None)
    # 000106  LOAD_CONST 1 (None)
    # 000108  PRECALL 2
    # 000112  CALL 2
    # 000122  POP_TOP
    # 000124  JUMP_FORWARD 11 (to 148)
    # 000126  PUSH_EXC_INFO
    # 000128  WITH_EXCEPT_START
    # 000130  POP_JUMP_FORWARD_IF_TRUE 4 (to 140)
    # 000132  RERAISE 2
    # 000134  COPY 3
    # 000136  POP_EXCEPT
    # 000138  RERAISE 1
    # 000140  POP_TOP
    # 000142  POP_EXCEPT
    # 000144  POP_TOP
    # 000146  POP_TOP
    # 000148  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000150  MAKE_FUNCTION 0
    # 000152  STORE_NAME 6 (good)
    # 000154  LOAD_CLOSURE 0 (__class__)
    # 000156  BUILD_TUPLE 1
    # 000158  LOAD_CONST 3 (<marshal kind 19, count 0>)
    # 000160  MAKE_FUNCTION 8 (closure)
    # 000162  STORE_NAME 7 (cell)
    # 000164  LOAD_CLOSURE 0 (__class__)
    # 000166  BUILD_TUPLE 1
    # 000168  LOAD_CONST 4 (<marshal kind 19, count 0>)
    # 000170  MAKE_FUNCTION 8 (closure)
    # 000172  STORE_NAME 8 (implicit_cell)
    # 000174  LOAD_CLOSURE 0 (__class__)
    # 000176  COPY 1
    # 000178  STORE_NAME 9 (__classcell__)
    # 000180  RETURN_VALUE
    # exception table: 31 encoded bytes (validated)
    # exception bytes +0: 88 01 3f 03 8a 0a 21 02 94 0d 3f 03 a1 0f 30 05
    # exception bytes +16: b0 03 3f 03 bf 04 41 03 07 c1 06 01 41 03 07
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
