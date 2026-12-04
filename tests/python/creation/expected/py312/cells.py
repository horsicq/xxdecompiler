# INCOMPLETE Python module; marked fallback bodies are not recovered source
def outer(seed):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        captured = None
    # CPython 3.12, first line 3; 202 code bytes
    # 000000  MAKE_CELL 4 (captured)
    # 000002  RESUME 0
    # 000004  LOAD_FAST 0 (seed)
    # 000006  STORE_DEREF 4 (captured)
    # 000008  LOAD_GLOBAL 0 (resource)
    # 000018  BEFORE_WITH
    # 000020  POP_TOP
    # 000022  NOP
    # 000024  LOAD_GLOBAL 3 (NULL + unknown_action)
    # 000034  CALL 0
    # 000042  POP_TOP
    # 000044  LOAD_GLOBAL 4 (needs_release)
    # 000054  POP_JUMP_IF_FALSE 11 (to 78)
    # 000056  LOAD_GLOBAL 7 (NULL + release_resource)
    # 000066  CALL 0
    # 000074  POP_TOP
    # 000076  NOP
    # 000078  LOAD_CONST 0 (None)
    # 000080  LOAD_CONST 0 (None)
    # 000082  LOAD_CONST 0 (None)
    # 000084  CALL 2
    # 000092  POP_TOP
    # 000094  LOAD_CLOSURE 4 (captured)
    # 000096  BUILD_TUPLE 1
    # 000098  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000100  MAKE_FUNCTION 8 (closure)
    # 000102  STORE_FAST 1 (inner)
    # 000104  LOAD_CLOSURE 4 (captured)
    # 000106  BUILD_TUPLE 1
    # 000108  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000110  MAKE_FUNCTION 8 (closure)
    # 000112  STORE_FAST 2 (mutator)
    # 000114  LOAD_CLOSURE 4 (captured)
    # 000116  BUILD_TUPLE 1
    # 000118  LOAD_CONST 3 (<marshal kind 19, count 0>)
    # 000120  MAKE_FUNCTION 8 (closure)
    # 000122  STORE_FAST 3 (anonymous)
    # 000124  LOAD_FAST 1 (inner)
    # 000126  LOAD_FAST 2 (mutator)
    # 000128  LOAD_FAST 3 (anonymous)
    # 000130  BUILD_TUPLE 3
    # 000132  RETURN_VALUE
    # 000134  PUSH_EXC_INFO
    # 000136  LOAD_GLOBAL 4 (needs_release)
    # 000146  POP_JUMP_IF_FALSE 11 (to 170)
    # 000148  LOAD_GLOBAL 7 (NULL + release_resource)
    # 000158  CALL 0
    # 000166  POP_TOP
    # 000168  RERAISE 0
    # 000170  RERAISE 0
    # 000172  COPY 3
    # 000174  POP_EXCEPT
    # 000176  RERAISE 1
    # 000178  PUSH_EXC_INFO
    # 000180  WITH_EXCEPT_START
    # 000182  POP_JUMP_IF_TRUE 1 (to 186)
    # 000184  RERAISE 2
    # 000186  POP_TOP
    # 000188  POP_EXCEPT
    # 000190  POP_TOP
    # 000192  POP_TOP
    # 000194  JUMP_BACKWARD 51 (to 94)
    # 000196  COPY 3
    # 000198  POP_EXCEPT
    # 000200  RERAISE 1
    # exception table: 33 encoded bytes (validated)
    # exception bytes +0: 8a 01 41 19 03 8c 0a 41 03 02 96 11 41 19 03 c1
    # exception bytes +16: 03 13 41 16 05 c1 16 03 41 19 03 c1 19 05 41 22
    # exception bytes +32: 07
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def inner(value):
        return captured + value
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def mutator(value):
        nonlocal captured
        captured = value
        return captured
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    (lambda value: captured + value + 2)
class Container:
    # FALLBACK code object 5; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.12, first line 20; 152 code bytes
    # 000000  MAKE_CELL 0 (__class__)
    # 000002  RESUME 0
    # 000004  LOAD_NAME 0 (__name__)
    # 000006  STORE_NAME 1 (__module__)
    # 000008  LOAD_CONST 0 (Container)
    # 000010  STORE_NAME 2 (__qualname__)
    # 000012  LOAD_NAME 3 (resource)
    # 000014  BEFORE_WITH
    # 000016  POP_TOP
    # 000018  NOP
    # 000020  PUSH_NULL
    # 000022  LOAD_NAME 4 (unknown_action)
    # 000024  CALL 0
    # 000032  POP_TOP
    # 000034  LOAD_NAME 5 (needs_release)
    # 000036  POP_JUMP_IF_FALSE 8 (to 54)
    # 000038  PUSH_NULL
    # 000040  LOAD_NAME 6 (release_resource)
    # 000042  CALL 0
    # 000050  POP_TOP
    # 000052  NOP
    # 000054  LOAD_CONST 1 (None)
    # 000056  LOAD_CONST 1 (None)
    # 000058  LOAD_CONST 1 (None)
    # 000060  CALL 2
    # 000068  POP_TOP
    # 000070  LOAD_CLOSURE 0 (__class__)
    # 000072  BUILD_TUPLE 1
    # 000074  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000076  MAKE_FUNCTION 8 (closure)
    # 000078  STORE_NAME 7 (class_cell)
    # 000080  LOAD_CLOSURE 0 (__class__)
    # 000082  BUILD_TUPLE 1
    # 000084  LOAD_CONST 3 (<marshal kind 19, count 0>)
    # 000086  MAKE_FUNCTION 8 (closure)
    # 000088  STORE_NAME 8 (super_cell)
    # 000090  LOAD_CLOSURE 0 (__class__)
    # 000092  COPY 1
    # 000094  STORE_NAME 9 (__classcell__)
    # 000096  RETURN_VALUE
    # 000098  PUSH_EXC_INFO
    # 000100  LOAD_NAME 5 (needs_release)
    # 000102  POP_JUMP_IF_FALSE 8 (to 120)
    # 000104  PUSH_NULL
    # 000106  LOAD_NAME 6 (release_resource)
    # 000108  CALL 0
    # 000116  POP_TOP
    # 000118  RERAISE 0
    # 000120  RERAISE 0
    # 000122  COPY 3
    # 000124  POP_EXCEPT
    # 000126  RERAISE 1
    # 000128  PUSH_EXC_INFO
    # 000130  WITH_EXCEPT_START
    # 000132  POP_JUMP_IF_TRUE 1 (to 136)
    # 000134  RERAISE 2
    # 000136  POP_TOP
    # 000138  POP_EXCEPT
    # 000140  POP_TOP
    # 000142  POP_TOP
    # 000144  JUMP_BACKWARD 38 (to 70)
    # 000146  COPY 3
    # 000148  POP_EXCEPT
    # 000150  RERAISE 1
    # exception table: 29 encoded bytes (validated)
    # exception bytes +0: 88 01 41 00 03 8a 07 31 02 91 0a 41 00 03 b1 0c
    # exception bytes +16: 3d 05 bd 03 41 00 03 c1 00 05 41 09 07
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def class_cell(self):
        return __class__
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def super_cell(self):
        return super()
