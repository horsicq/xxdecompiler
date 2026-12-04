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
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.10, first line 20; 112 code bytes
    # 000000  LOAD_NAME 0 (__name__)
    # 000002  STORE_NAME 1 (__module__)
    # 000004  LOAD_CONST 0 (Container)
    # 000006  STORE_NAME 2 (__qualname__)
    # 000008  LOAD_NAME 3 (resource)
    # 000010  SETUP_WITH 26 (to 64)
    # 000012  POP_TOP
    # 000014  SETUP_FINALLY 10 (to 36)
    # 000016  LOAD_NAME 4 (unknown_action)
    # 000018  CALL_FUNCTION 0
    # 000020  POP_TOP
    # 000022  POP_BLOCK
    # 000024  LOAD_NAME 5 (needs_release)
    # 000026  POP_JUMP_IF_FALSE 17 (to 34)
    # 000028  LOAD_NAME 6 (release_resource)
    # 000030  CALL_FUNCTION 0
    # 000032  POP_TOP
    # 000034  JUMP_FORWARD 7 (to 50)
    # 000036  LOAD_NAME 5 (needs_release)
    # 000038  POP_JUMP_IF_FALSE 24 (to 48)
    # 000040  LOAD_NAME 6 (release_resource)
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
    # 000080  LOAD_CLOSURE 0 (__class__)
    # 000082  BUILD_TUPLE 1
    # 000084  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000086  LOAD_CONST 3 (Container.class_cell)
    # 000088  MAKE_FUNCTION 8 (closure)
    # 000090  STORE_NAME 7 (class_cell)
    # 000092  LOAD_CLOSURE 0 (__class__)
    # 000094  BUILD_TUPLE 1
    # 000096  LOAD_CONST 4 (<marshal kind 19, count 0>)
    # 000098  LOAD_CONST 5 (Container.super_cell)
    # 000100  MAKE_FUNCTION 8 (closure)
    # 000102  STORE_NAME 8 (super_cell)
    # 000104  LOAD_CLOSURE 0 (__class__)
    # 000106  DUP_TOP
    # 000108  STORE_NAME 9 (__classcell__)
    # 000110  RETURN_VALUE
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def class_cell(self):
        return __class__
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def super_cell(self):
        return super()
