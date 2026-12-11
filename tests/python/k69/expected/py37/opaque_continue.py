# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(items):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: for-body latch/exit
    ...
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        items = None
    # CPython 3.7, first line 5; 38 code bytes
    # 000000  LOAD_CLOSURE 0 (items) | 000002  BUILD_TUPLE 1 | 000004  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000006  LOAD_CONST 2 (f.<locals>.helper) | 000008  MAKE_FUNCTION 8 | 000010  STORE_FAST 1 (helper) | 000012  SETUP_LOOP 20 (to 34) | 000014  LOAD_DEREF 0 (items) | 000016  GET_ITER | 000018  FOR_ITER 12 (to 32) | 000020  STORE_FAST 2 (item) | 000022  JUMP_ABSOLUTE 18 (to 18) | 000024  LOAD_GLOBAL 0 (tail) | 000026  CALL_FUNCTION 0 | 000028  POP_TOP | 000030  JUMP_ABSOLUTE 18 (to 18) | 000032  POP_BLOCK | 000034  LOAD_CONST 0 (None) | 000036  RETURN_VALUE | 
    # FALLBACK detached definition; defaults, annotations, decorators and bases unknown
    def helper():
        # FALLBACK code object 2; creation site recovered; body unavailable
        # legacy opaque-parent capture would expose a protected child; protected admission is pending
        ...
        if False:
            items
        # CPython 3.7, first line 6; 114 code bytes
        # 000000  SETUP_EXCEPT 10 (to 12) | 000002  LOAD_GLOBAL 0 (consume) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  POP_BLOCK | 000010  JUMP_FORWARD 66 (to 78) | 000012  DUP_TOP | 000014  LOAD_GLOBAL 1 (Error) | 000016  COMPARE_OP 10 (exception match) | 000018  POP_JUMP_IF_FALSE 52 (to 52) | 000020  POP_TOP | 000022  STORE_FAST 0 (error) | 000024  POP_TOP | 000026  SETUP_FINALLY 12 (to 40) | 000028  LOAD_GLOBAL 2 (use) | 000030  LOAD_FAST 0 (error) | 000032  CALL_FUNCTION 1 | 000034  POP_TOP | 000036  POP_BLOCK | 000038  LOAD_CONST 0 (None) | 000040  LOAD_CONST 0 (None) | 000042  STORE_FAST 0 (error) | 000044  DELETE_FAST 0 (error) | 000046  END_FINALLY | 000048  POP_EXCEPT | 000050  JUMP_FORWARD 26 (to 78) | 000052  DUP_TOP | 000054  LOAD_GLOBAL 3 (Other) | 000056  COMPARE_OP 10 (exception match) | 000058  POP_JUMP_IF_FALSE 76 (to 76) | 000060  POP_TOP | 000062  POP_TOP | 000064  POP_TOP | 000066  LOAD_GLOBAL 4 (recover) | 000068  CALL_FUNCTION 0 | 000070  POP_TOP | 000072  POP_EXCEPT | 000074  JUMP_FORWARD 2 (to 78) | 000076  END_FINALLY | 000078  LOAD_GLOBAL 5 (sum) | 000080  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000082  LOAD_CONST 2 (f.<locals>.helper.<locals>.<genexpr>) | 000084  MAKE_FUNCTION 0 | 000086  LOAD_DEREF 0 (items) | 000088  GET_ITER | 000090  CALL_FUNCTION 1 | 000092  CALL_FUNCTION 1 | 000094  POP_TOP | 000096  LOAD_GLOBAL 5 (sum) | 000098  LOAD_CONST 3 (<marshal kind 19, count 0>) | 000100  LOAD_CONST 2 (f.<locals>.helper.<locals>.<genexpr>) | 000102  MAKE_FUNCTION 0 | 000104  LOAD_DEREF 0 (items) | 000106  GET_ITER | 000108  CALL_FUNCTION 1 | 000110  CALL_FUNCTION 1 | 000112  RETURN_VALUE | 
        # detached implicit child; outer iterable is unknown; () is an opaque placeholder
        (
        value for value in ())
        # detached implicit child; outer iterable is unknown; () is an opaque placeholder
        (
        value + 1 for value in ())
