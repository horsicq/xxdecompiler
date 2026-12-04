# INCOMPLETE Python module; marked fallback bodies are not recovered source
# opaque compiler bindings only; imports and values are not recovered source
if False:
    import _ as dependency
# source traversal would change name/local/constant table order
...
# CPython 3.13, first line 1; 202 code bytes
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
# 000068  LOAD_CONST 1 (0)
# 000070  LOAD_CONST 0 (None)
# 000072  IMPORT_NAME 3 (invented_module)
# 000074  STORE_NAME 4 (dependency)
# 000076  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000078  MAKE_FUNCTION
# 000080  STORE_NAME 5 (imported_call)
# 000082  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000084  MAKE_FUNCTION
# 000086  STORE_NAME 6 (power)
# 000088  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000090  MAKE_FUNCTION
# 000092  STORE_NAME 7 (parameters)
# 000094  LOAD_BUILD_CLASS
# 000096  PUSH_NULL
# 000098  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000100  MAKE_FUNCTION
# 000102  LOAD_CONST 6 (Opaque)
# 000104  CALL 2
# 000112  STORE_NAME 8 (Opaque)
# 000114  LOAD_CONST 7 (<marshal kind 19, count 0>)
# 000116  MAKE_FUNCTION
# 000118  STORE_NAME 9 (enclosing)
# 000120  LOAD_CONST 8 (<marshal kind 19, count 0>)
# 000122  MAKE_FUNCTION
# 000124  STORE_NAME 10 (anonymous)
# 000126  RETURN_CONST 0 (None)
# 000128  PUSH_EXC_INFO
# 000130  LOAD_NAME 0 (guard)
# 000132  TO_BOOL
# 000140  POP_JUMP_IF_FALSE 8 (to 160)
# 000144  LOAD_NAME 2 (cleanup)
# 000146  PUSH_NULL
# 000148  CALL 0
# 000156  POP_TOP
# 000158  RERAISE 0
# 000160  RERAISE 0
# 000162  COPY 3
# 000164  POP_EXCEPT
# 000166  RERAISE 1
# 000168  PUSH_EXC_INFO
# 000170  WITH_EXCEPT_START
# 000172  TO_BOOL
# 000180  POP_JUMP_IF_TRUE 1 (to 186)
# 000184  RERAISE 2
# 000186  POP_TOP
# 000188  POP_EXCEPT
# 000190  POP_TOP
# 000192  POP_TOP
# 000194  JUMP_BACKWARD_NO_INTERRUPT 64 (to 68)
# 000196  COPY 3
# 000198  POP_EXCEPT
# 000200  RERAISE 1
# exception table: 33 encoded bytes (validated)
# exception bytes +0: 83 01 41 14 03 85 07 41 00 02 8c 0e 41 14 03 c1
# exception bytes +16: 00 11 41 11 05 c1 11 03 41 14 03 c1 14 0a 41 22
# exception bytes +32: 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def imported_call(value):
    return (None or dependency.transform)(value)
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
    # CPython 3.13, first line 26; 198 code bytes
    # 000000  MAKE_CELL 0 (__class__)
    # 000002  RESUME 0
    # 000004  LOAD_NAME 0 (__name__)
    # 000006  STORE_NAME 1 (__module__)
    # 000008  LOAD_CONST 0 (Opaque)
    # 000010  STORE_NAME 2 (__qualname__)
    # 000012  LOAD_CONST 1 (26)
    # 000014  STORE_NAME 3 (__firstlineno__)
    # 000016  LOAD_NAME 4 (guard)
    # 000018  BEFORE_WITH
    # 000020  POP_TOP
    # 000022  NOP
    # 000024  LOAD_NAME 5 (action)
    # 000026  PUSH_NULL
    # 000028  CALL 0
    # 000036  POP_TOP
    # 000038  LOAD_NAME 4 (guard)
    # 000040  TO_BOOL
    # 000048  POP_JUMP_IF_FALSE 7 (to 66)
    # 000052  LOAD_NAME 6 (cleanup)
    # 000054  PUSH_NULL
    # 000056  CALL 0
    # 000064  POP_TOP
    # 000066  LOAD_CONST 2 (None)
    # 000068  LOAD_CONST 2 (None)
    # 000070  LOAD_CONST 2 (None)
    # 000072  CALL 2
    # 000080  POP_TOP
    # 000082  LOAD_CONST 3 (<marshal kind 19, count 0>)
    # 000084  MAKE_FUNCTION
    # 000086  STORE_NAME 7 (good)
    # 000088  LOAD_FAST 0 (__class__)
    # 000090  BUILD_TUPLE 1
    # 000092  LOAD_CONST 4 (<marshal kind 19, count 0>)
    # 000094  MAKE_FUNCTION
    # 000096  SET_FUNCTION_ATTRIBUTE 8 (closure)
    # 000098  STORE_NAME 8 (cell)
    # 000100  LOAD_FAST 0 (__class__)
    # 000102  BUILD_TUPLE 1
    # 000104  LOAD_CONST 5 (<marshal kind 19, count 0>)
    # 000106  MAKE_FUNCTION
    # 000108  SET_FUNCTION_ATTRIBUTE 8 (closure)
    # 000110  STORE_NAME 9 (implicit_cell)
    # 000112  LOAD_CONST 6 (<marshal kind 14, count 0>)
    # 000114  STORE_NAME 10 (__static_attributes__)
    # 000116  LOAD_FAST 0 (__class__)
    # 000118  COPY 1
    # 000120  STORE_NAME 11 (__classcell__)
    # 000122  RETURN_VALUE
    # 000124  PUSH_EXC_INFO
    # 000126  LOAD_NAME 4 (guard)
    # 000128  TO_BOOL
    # 000136  POP_JUMP_IF_FALSE 8 (to 156)
    # 000140  LOAD_NAME 6 (cleanup)
    # 000142  PUSH_NULL
    # 000144  CALL 0
    # 000152  POP_TOP
    # 000154  RERAISE 0
    # 000156  RERAISE 0
    # 000158  COPY 3
    # 000160  POP_EXCEPT
    # 000162  RERAISE 1
    # 000164  PUSH_EXC_INFO
    # 000166  WITH_EXCEPT_START
    # 000168  TO_BOOL
    # 000176  POP_JUMP_IF_TRUE 1 (to 182)
    # 000180  RERAISE 2
    # 000182  POP_TOP
    # 000184  POP_EXCEPT
    # 000186  POP_TOP
    # 000188  POP_TOP
    # 000190  JUMP_BACKWARD_NO_INTERRUPT 55 (to 82)
    # 000192  COPY 3
    # 000194  POP_EXCEPT
    # 000196  RERAISE 1
    # exception table: 31 encoded bytes (validated)
    # exception bytes +0: 8a 01 41 12 03 8c 07 3e 02 93 0e 41 12 03 be 11
    # exception bytes +16: 41 0f 05 c1 0f 03 41 12 03 c1 12 0a 41 20 07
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
