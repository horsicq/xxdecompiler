# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.11, first line 1; 172 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 0 (<marshal kind 19, count 0>)
# 000004  MAKE_FUNCTION 0
# 000006  STORE_NAME 0 (outer)
# 000008  LOAD_NAME 1 (resource)
# 000010  BEFORE_WITH
# 000012  POP_TOP
# 000014  NOP
# 000016  PUSH_NULL
# 000018  LOAD_NAME 2 (unknown_action)
# 000020  PRECALL 0
# 000024  CALL 0
# 000034  POP_TOP
# 000036  LOAD_NAME 3 (needs_release)
# 000038  POP_JUMP_FORWARD_IF_FALSE 10 (to 60)
# 000040  PUSH_NULL
# 000042  LOAD_NAME 4 (release_resource)
# 000044  PRECALL 0
# 000048  CALL 0
# 000058  POP_TOP
# 000060  JUMP_FORWARD 18 (to 98)
# 000062  PUSH_EXC_INFO
# 000064  LOAD_NAME 3 (needs_release)
# 000066  POP_JUMP_FORWARD_IF_FALSE 11 (to 90)
# 000068  PUSH_NULL
# 000070  LOAD_NAME 4 (release_resource)
# 000072  PRECALL 0
# 000076  CALL 0
# 000086  POP_TOP
# 000088  RERAISE 0
# 000090  RERAISE 0
# 000092  COPY 3
# 000094  POP_EXCEPT
# 000096  RERAISE 1
# 000098  LOAD_CONST 1 (None)
# 000100  LOAD_CONST 1 (None)
# 000102  LOAD_CONST 1 (None)
# 000104  PRECALL 2
# 000108  CALL 2
# 000118  POP_TOP
# 000120  JUMP_FORWARD 11 (to 144)
# 000122  PUSH_EXC_INFO
# 000124  WITH_EXCEPT_START
# 000126  POP_JUMP_FORWARD_IF_TRUE 4 (to 136)
# 000128  RERAISE 2
# 000130  COPY 3
# 000132  POP_EXCEPT
# 000134  RERAISE 1
# 000136  POP_TOP
# 000138  POP_EXCEPT
# 000140  POP_TOP
# 000142  POP_TOP
# 000144  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000146  MAKE_FUNCTION 0
# 000148  LOAD_NAME 5 (values)
# 000150  GET_ITER
# 000152  PRECALL 0
# 000156  CALL 0
# 000166  STORE_NAME 6 (detached_generator)
# 000168  LOAD_CONST 1 (None)
# 000170  RETURN_VALUE
# exception table: 31 encoded bytes (validated)
# exception bytes +0: 86 01 3d 03 88 0a 1f 02 92 0d 3d 03 9f 0f 2e 05
# exception bytes +16: ae 03 3d 03 bd 04 41 01 07 c1 04 01 41 01 07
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
