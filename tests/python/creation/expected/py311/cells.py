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
    # CPython 3.11, first line 20; 176 code bytes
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
    # 000024  PRECALL 0
    # 000028  CALL 0
    # 000038  POP_TOP
    # 000040  LOAD_NAME 5 (needs_release)
    # 000042  POP_JUMP_FORWARD_IF_FALSE 10 (to 64)
    # 000044  PUSH_NULL
    # 000046  LOAD_NAME 6 (release_resource)
    # 000048  PRECALL 0
    # 000052  CALL 0
    # 000062  POP_TOP
    # 000064  JUMP_FORWARD 18 (to 102)
    # 000066  PUSH_EXC_INFO
    # 000068  LOAD_NAME 5 (needs_release)
    # 000070  POP_JUMP_FORWARD_IF_FALSE 11 (to 94)
    # 000072  PUSH_NULL
    # 000074  LOAD_NAME 6 (release_resource)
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
    # 000148  LOAD_CLOSURE 0 (__class__)
    # 000150  BUILD_TUPLE 1
    # 000152  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000154  MAKE_FUNCTION 8 (closure)
    # 000156  STORE_NAME 7 (class_cell)
    # 000158  LOAD_CLOSURE 0 (__class__)
    # 000160  BUILD_TUPLE 1
    # 000162  LOAD_CONST 3 (<marshal kind 19, count 0>)
    # 000164  MAKE_FUNCTION 8 (closure)
    # 000166  STORE_NAME 8 (super_cell)
    # 000168  LOAD_CLOSURE 0 (__class__)
    # 000170  COPY 1
    # 000172  STORE_NAME 9 (__classcell__)
    # 000174  RETURN_VALUE
    # exception table: 31 encoded bytes (validated)
    # exception bytes +0: 88 01 3f 03 8a 0a 21 02 94 0d 3f 03 a1 0f 30 05
    # exception bytes +16: b0 03 3f 03 bf 04 41 03 07 c1 06 01 41 03 07
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def class_cell(self):
        return __class__
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def super_cell(self):
        return super()
