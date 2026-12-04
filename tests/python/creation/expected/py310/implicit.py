# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.10, first line 1; 98 code bytes
# 000000  LOAD_CONST 0 (<marshal kind 19, count 0>)
# 000002  LOAD_CONST 1 (outer)
# 000004  MAKE_FUNCTION 0
# 000006  STORE_NAME 0 (outer)
# 000008  LOAD_NAME 1 (resource)
# 000010  SETUP_WITH 26 (to 64)
# 000012  POP_TOP
# 000014  SETUP_FINALLY 10 (to 36)
# 000016  LOAD_NAME 2 (unknown_action)
# 000018  CALL_FUNCTION 0
# 000020  POP_TOP
# 000022  POP_BLOCK
# 000024  LOAD_NAME 3 (needs_release)
# 000026  POP_JUMP_IF_FALSE 17 (to 34)
# 000028  LOAD_NAME 4 (release_resource)
# 000030  CALL_FUNCTION 0
# 000032  POP_TOP
# 000034  JUMP_FORWARD 7 (to 50)
# 000036  LOAD_NAME 3 (needs_release)
# 000038  POP_JUMP_IF_FALSE 24 (to 48)
# 000040  LOAD_NAME 4 (release_resource)
# 000042  CALL_FUNCTION 0
# 000044  POP_TOP
# 000046  RERAISE 0
# 000048  RERAISE 0
# 000050  POP_BLOCK
# 000052  LOAD_CONST 2 (None)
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
# 000080  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000082  LOAD_CONST 4 (<genexpr>)
# 000084  MAKE_FUNCTION 0
# 000086  LOAD_NAME 5 (values)
# 000088  GET_ITER
# 000090  CALL_FUNCTION 1
# 000092  STORE_NAME 6 (detached_generator)
# 000094  LOAD_CONST 2 (None)
# 000096  RETURN_VALUE
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def outer(seed):
    with resource:
        try:
            unknown_action()
        finally:
            if needs_release:
                release_resource()
    first = (value + seed for value in source if value)
    second = (value * seed for value in source)
    collected = [value + seed for value in source]
    mapped = {value: value + seed for value in source}
    unique = {value + seed for value in source}
    return first, second, collected, mapped, unique
# detached implicit child; outer iterable is unknown; () is an opaque placeholder
(item + 1 for item in ())
