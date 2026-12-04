# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.10, first line 1; 138 code bytes
# 000000  LOAD_NAME 0 (guard)
# 000002  SETUP_WITH 26 (to 56)
# 000004  POP_TOP
# 000006  SETUP_FINALLY 10 (to 28)
# 000008  LOAD_NAME 1 (action)
# 000010  CALL_FUNCTION 0
# 000012  POP_TOP
# 000014  POP_BLOCK
# 000016  LOAD_NAME 0 (guard)
# 000018  POP_JUMP_IF_FALSE 13 (to 26)
# 000020  LOAD_NAME 2 (cleanup)
# 000022  CALL_FUNCTION 0
# 000024  POP_TOP
# 000026  JUMP_FORWARD 7 (to 42)
# 000028  LOAD_NAME 0 (guard)
# 000030  POP_JUMP_IF_FALSE 20 (to 40)
# 000032  LOAD_NAME 2 (cleanup)
# 000034  CALL_FUNCTION 0
# 000036  POP_TOP
# 000038  RERAISE 0
# 000040  RERAISE 0
# 000042  POP_BLOCK
# 000044  LOAD_CONST 0 (None)
# 000046  DUP_TOP
# 000048  DUP_TOP
# 000050  CALL_FUNCTION 3
# 000052  POP_TOP
# 000054  JUMP_FORWARD 8 (to 72)
# 000056  WITH_EXCEPT_START
# 000058  POP_JUMP_IF_TRUE 31 (to 62)
# 000060  RERAISE 1
# 000062  POP_TOP
# 000064  POP_TOP
# 000066  POP_TOP
# 000068  POP_EXCEPT
# 000070  POP_TOP
# 000072  LOAD_CONST 1 (0)
# 000074  LOAD_CONST 0 (None)
# 000076  IMPORT_NAME 3 (invented_module)
# 000078  STORE_NAME 4 (dependency)
# 000080  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000082  LOAD_CONST 3 (imported_call)
# 000084  MAKE_FUNCTION 0
# 000086  STORE_NAME 5 (imported_call)
# 000088  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000090  LOAD_CONST 5 (power)
# 000092  MAKE_FUNCTION 0
# 000094  STORE_NAME 6 (power)
# 000096  LOAD_CONST 6 (<marshal kind 19, count 0>)
# 000098  LOAD_CONST 7 (parameters)
# 000100  MAKE_FUNCTION 0
# 000102  STORE_NAME 7 (parameters)
# 000104  LOAD_BUILD_CLASS
# 000106  LOAD_CONST 8 (<marshal kind 19, count 0>)
# 000108  LOAD_CONST 9 (Opaque)
# 000110  MAKE_FUNCTION 0
# 000112  LOAD_CONST 9 (Opaque)
# 000114  CALL_FUNCTION 2
# 000116  STORE_NAME 8 (Opaque)
# 000118  LOAD_CONST 10 (<marshal kind 19, count 0>)
# 000120  LOAD_CONST 11 (enclosing)
# 000122  MAKE_FUNCTION 0
# 000124  STORE_NAME 9 (enclosing)
# 000126  LOAD_CONST 12 (<marshal kind 19, count 0>)
# 000128  LOAD_CONST 13 (<lambda>)
# 000130  MAKE_FUNCTION 0
# 000132  STORE_NAME 10 (anonymous)
# 000134  LOAD_CONST 0 (None)
# 000136  RETURN_VALUE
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
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.10, first line 26; 120 code bytes
    # 000000  LOAD_NAME 0 (__name__)
    # 000002  STORE_NAME 1 (__module__)
    # 000004  LOAD_CONST 0 (Opaque)
    # 000006  STORE_NAME 2 (__qualname__)
    # 000008  LOAD_NAME 3 (guard)
    # 000010  SETUP_WITH 26 (to 64)
    # 000012  POP_TOP
    # 000014  SETUP_FINALLY 10 (to 36)
    # 000016  LOAD_NAME 4 (action)
    # 000018  CALL_FUNCTION 0
    # 000020  POP_TOP
    # 000022  POP_BLOCK
    # 000024  LOAD_NAME 3 (guard)
    # 000026  POP_JUMP_IF_FALSE 17 (to 34)
    # 000028  LOAD_NAME 5 (cleanup)
    # 000030  CALL_FUNCTION 0
    # 000032  POP_TOP
    # 000034  JUMP_FORWARD 7 (to 50)
    # 000036  LOAD_NAME 3 (guard)
    # 000038  POP_JUMP_IF_FALSE 24 (to 48)
    # 000040  LOAD_NAME 5 (cleanup)
    # 000042  CALL_FUNCTION 0
    # 000044  POP_TOP
    # 000046  RERAISE 0
    # 000048  RERAISE 0
    # 000050  POP_BLOCK
    # 000052  LOAD_CONST 1 (None)
    # 000054  DUP_TOP
    # 000056  DUP_TOP
    # 000058  CALL_FUNCTION 3
    # 000060  POP_TOP
    # 000062  JUMP_FORWARD 8 (to 80)
    # 000064  WITH_EXCEPT_START
    # 000066  POP_JUMP_IF_TRUE 35 (to 70)
    # 000068  RERAISE 1
    # 000070  POP_TOP
    # 000072  POP_TOP
    # 000074  POP_TOP
    # 000076  POP_EXCEPT
    # 000078  POP_TOP
    # 000080  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000082  LOAD_CONST 3 (Opaque.good)
    # 000084  MAKE_FUNCTION 0
    # 000086  STORE_NAME 6 (good)
    # 000088  LOAD_CLOSURE 0 (__class__)
    # 000090  BUILD_TUPLE 1
    # 000092  LOAD_CONST 4 (<marshal kind 19, count 0>)
    # 000094  LOAD_CONST 5 (Opaque.cell)
    # 000096  MAKE_FUNCTION 8 (closure)
    # 000098  STORE_NAME 7 (cell)
    # 000100  LOAD_CLOSURE 0 (__class__)
    # 000102  BUILD_TUPLE 1
    # 000104  LOAD_CONST 6 (<marshal kind 19, count 0>)
    # 000106  LOAD_CONST 7 (Opaque.implicit_cell)
    # 000108  MAKE_FUNCTION 8 (closure)
    # 000110  STORE_NAME 8 (implicit_cell)
    # 000112  LOAD_CLOSURE 0 (__class__)
    # 000114  DUP_TOP
    # 000116  STORE_NAME 9 (__classcell__)
    # 000118  RETURN_VALUE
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
