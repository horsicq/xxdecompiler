# INCOMPLETE Python module; marked fallback bodies are not recovered source
def outer(seed):
    captured = seed
    with resource:
        try:
            unknown_action()
        finally:
            if needs_release:
                release_resource()
    def inner(value):
        return captured + value
    def mutator(value):
        nonlocal captured
        captured = value
        return captured
    anonymous = lambda value: captured + value + 2
    return inner, mutator, anonymous
class Container:
    # FALLBACK code object 5; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.13, first line 20; 192 code bytes
    # 000000  MAKE_CELL 0 (__class__)
    # 000002  RESUME 0
    # 000004  LOAD_NAME 0 (__name__)
    # 000006  STORE_NAME 1 (__module__)
    # 000008  LOAD_CONST 0 (Container)
    # 000010  STORE_NAME 2 (__qualname__)
    # 000012  LOAD_CONST 1 (20)
    # 000014  STORE_NAME 3 (__firstlineno__)
    # 000016  LOAD_NAME 4 (resource)
    # 000018  BEFORE_WITH
    # 000020  POP_TOP
    # 000022  NOP
    # 000024  LOAD_NAME 5 (unknown_action)
    # 000026  PUSH_NULL
    # 000028  CALL 0
    # 000036  POP_TOP
    # 000038  LOAD_NAME 6 (needs_release)
    # 000040  TO_BOOL
    # 000048  POP_JUMP_IF_FALSE 7 (to 66)
    # 000052  LOAD_NAME 7 (release_resource)
    # 000054  PUSH_NULL
    # 000056  CALL 0
    # 000064  POP_TOP
    # 000066  LOAD_CONST 2 (None)
    # 000068  LOAD_CONST 2 (None)
    # 000070  LOAD_CONST 2 (None)
    # 000072  CALL 2
    # 000080  POP_TOP
    # 000082  LOAD_FAST 0 (__class__)
    # 000084  BUILD_TUPLE 1
    # 000086  LOAD_CONST 3 (<marshal kind 19, count 0>)
    # 000088  MAKE_FUNCTION
    # 000090  SET_FUNCTION_ATTRIBUTE 8 (closure)
    # 000092  STORE_NAME 8 (class_cell)
    # 000094  LOAD_FAST 0 (__class__)
    # 000096  BUILD_TUPLE 1
    # 000098  LOAD_CONST 4 (<marshal kind 19, count 0>)
    # 000100  MAKE_FUNCTION
    # 000102  SET_FUNCTION_ATTRIBUTE 8 (closure)
    # 000104  STORE_NAME 9 (super_cell)
    # 000106  LOAD_CONST 5 (<marshal kind 14, count 0>)
    # 000108  STORE_NAME 10 (__static_attributes__)
    # 000110  LOAD_FAST 0 (__class__)
    # 000112  COPY 1
    # 000114  STORE_NAME 11 (__classcell__)
    # 000116  RETURN_VALUE
    # 000118  PUSH_EXC_INFO
    # 000120  LOAD_NAME 6 (needs_release)
    # 000122  TO_BOOL
    # 000130  POP_JUMP_IF_FALSE 8 (to 150)
    # 000134  LOAD_NAME 7 (release_resource)
    # 000136  PUSH_NULL
    # 000138  CALL 0
    # 000146  POP_TOP
    # 000148  RERAISE 0
    # 000150  RERAISE 0
    # 000152  COPY 3
    # 000154  POP_EXCEPT
    # 000156  RERAISE 1
    # 000158  PUSH_EXC_INFO
    # 000160  WITH_EXCEPT_START
    # 000162  TO_BOOL
    # 000170  POP_JUMP_IF_TRUE 1 (to 176)
    # 000174  RERAISE 2
    # 000176  POP_TOP
    # 000178  POP_EXCEPT
    # 000180  POP_TOP
    # 000182  POP_TOP
    # 000184  JUMP_BACKWARD_NO_INTERRUPT 52 (to 82)
    # 000186  COPY 3
    # 000188  POP_EXCEPT
    # 000190  RERAISE 1
    # exception table: 31 encoded bytes (validated)
    # exception bytes +0: 8a 01 41 0f 03 8c 07 3b 02 93 0e 41 0f 03 bb 11
    # exception bytes +16: 41 0c 05 c1 0c 03 41 0f 03 c1 0f 0a 41 1d 07
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def class_cell(self):
        return __class__
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def super_cell(self):
        return super()
