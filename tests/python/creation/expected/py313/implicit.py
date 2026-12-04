# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.13, first line 1; 168 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 0 (<marshal kind 19, count 0>)
# 000004  MAKE_FUNCTION
# 000006  STORE_NAME 0 (outer)
# 000008  LOAD_NAME 1 (resource)
# 000010  BEFORE_WITH
# 000012  POP_TOP
# 000014  NOP
# 000016  LOAD_NAME 2 (unknown_action)
# 000018  PUSH_NULL
# 000020  CALL 0
# 000028  POP_TOP
# 000030  LOAD_NAME 3 (needs_release)
# 000032  TO_BOOL
# 000040  POP_JUMP_IF_FALSE 7 (to 58)
# 000044  LOAD_NAME 4 (release_resource)
# 000046  PUSH_NULL
# 000048  CALL 0
# 000056  POP_TOP
# 000058  LOAD_CONST 1 (None)
# 000060  LOAD_CONST 1 (None)
# 000062  LOAD_CONST 1 (None)
# 000064  CALL 2
# 000072  POP_TOP
# 000074  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000076  MAKE_FUNCTION
# 000078  LOAD_NAME 5 (values)
# 000080  GET_ITER
# 000082  CALL 0
# 000090  STORE_NAME 6 (detached_generator)
# 000092  RETURN_CONST 1 (None)
# 000094  PUSH_EXC_INFO
# 000096  LOAD_NAME 3 (needs_release)
# 000098  TO_BOOL
# 000106  POP_JUMP_IF_FALSE 8 (to 126)
# 000110  LOAD_NAME 4 (release_resource)
# 000112  PUSH_NULL
# 000114  CALL 0
# 000122  POP_TOP
# 000124  RERAISE 0
# 000126  RERAISE 0
# 000128  COPY 3
# 000130  POP_EXCEPT
# 000132  RERAISE 1
# 000134  PUSH_EXC_INFO
# 000136  WITH_EXCEPT_START
# 000138  TO_BOOL
# 000146  POP_JUMP_IF_TRUE 1 (to 152)
# 000150  RERAISE 2
# 000152  POP_TOP
# 000154  POP_EXCEPT
# 000156  POP_TOP
# 000158  POP_TOP
# 000160  JUMP_BACKWARD_NO_INTERRUPT 44 (to 74)
# 000162  COPY 3
# 000164  POP_EXCEPT
# 000166  RERAISE 1
# exception table: 31 encoded bytes (validated)
# exception bytes +0: 86 01 41 03 03 88 07 2f 02 8f 0e 41 03 03 af 11
# exception bytes +16: 41 00 05 c1 00 03 41 03 03 c1 03 0a 41 11 07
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
