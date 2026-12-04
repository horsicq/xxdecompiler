# INCOMPLETE Python module; marked fallback bodies are not recovered source
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 152 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (guard)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  PUSH_NULL
# 000012  LOAD_NAME 1 (action)
# 000014  CALL 0
# 000022  POP_TOP
# 000024  LOAD_NAME 0 (guard)
# 000026  POP_JUMP_IF_FALSE 8 (to 44)
# 000028  PUSH_NULL
# 000030  LOAD_NAME 2 (cleanup)
# 000032  CALL 0
# 000040  POP_TOP
# 000042  NOP
# 000044  LOAD_CONST 0 (None)
# 000046  LOAD_CONST 0 (None)
# 000048  LOAD_CONST 0 (None)
# 000050  CALL 2
# 000058  POP_TOP
# 000060  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000062  MAKE_FUNCTION 0
# 000064  STORE_NAME 3 (argument_read)
# 000066  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000068  MAKE_FUNCTION 0
# 000070  STORE_NAME 4 (keyword_call)
# 000072  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000074  MAKE_FUNCTION 0
# 000076  STORE_NAME 5 (expanded_call)
# 000078  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000080  MAKE_FUNCTION 0
# 000082  STORE_NAME 6 (unrelated_read)
# 000084  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000086  MAKE_FUNCTION 0
# 000088  STORE_NAME 7 (comprehension_owner)
# 000090  LOAD_CONST 6 (<marshal kind 19, count 0>)
# 000092  MAKE_FUNCTION 0
# 000094  STORE_NAME 8 (generator_owner)
# 000096  RETURN_CONST 0 (None)
# 000098  PUSH_EXC_INFO
# 000100  LOAD_NAME 0 (guard)
# 000102  POP_JUMP_IF_FALSE 8 (to 120)
# 000104  PUSH_NULL
# 000106  LOAD_NAME 2 (cleanup)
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
# 000144  JUMP_BACKWARD 43 (to 60)
# 000146  COPY 3
# 000148  POP_EXCEPT
# 000150  RERAISE 1
# exception table: 29 encoded bytes (validated)
# exception bytes +0: 83 01 41 00 03 85 07 31 02 8c 0a 41 00 03 b1 0c
# exception bytes +16: 3d 05 bd 03 41 00 03 c1 00 05 41 09 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def argument_read(obj):
    return consume(obj.value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def keyword_call(obj, value):
    return obj.transform(value=value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def expanded_call(obj, values):
    return obj.transform(*values)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def unrelated_read(obj, value):
    item = obj.value
    return consume(item, value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def comprehension_owner(values):
    return [item for item in values if item.ready()]
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def generator_owner(values):
    return consume(item.ready() for item in values)
