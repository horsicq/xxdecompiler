# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.11, first line 1; 178 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (guard)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  PUSH_NULL
# 000012  LOAD_NAME 1 (action)
# 000014  PRECALL 0
# 000018  CALL 0
# 000028  POP_TOP
# 000030  LOAD_NAME 0 (guard)
# 000032  POP_JUMP_FORWARD_IF_FALSE 10 (to 54)
# 000034  PUSH_NULL
# 000036  LOAD_NAME 2 (cleanup)
# 000038  PRECALL 0
# 000042  CALL 0
# 000052  POP_TOP
# 000054  JUMP_FORWARD 18 (to 92)
# 000056  PUSH_EXC_INFO
# 000058  LOAD_NAME 0 (guard)
# 000060  POP_JUMP_FORWARD_IF_FALSE 11 (to 84)
# 000062  PUSH_NULL
# 000064  LOAD_NAME 2 (cleanup)
# 000066  PRECALL 0
# 000070  CALL 0
# 000080  POP_TOP
# 000082  RERAISE 0
# 000084  RERAISE 0
# 000086  COPY 3
# 000088  POP_EXCEPT
# 000090  RERAISE 1
# 000092  LOAD_CONST 0 (None)
# 000094  LOAD_CONST 0 (None)
# 000096  LOAD_CONST 0 (None)
# 000098  PRECALL 2
# 000102  CALL 2
# 000112  POP_TOP
# 000114  JUMP_FORWARD 11 (to 138)
# 000116  PUSH_EXC_INFO
# 000118  WITH_EXCEPT_START
# 000120  POP_JUMP_FORWARD_IF_TRUE 4 (to 130)
# 000122  RERAISE 2
# 000124  COPY 3
# 000126  POP_EXCEPT
# 000128  RERAISE 1
# 000130  POP_TOP
# 000132  POP_EXCEPT
# 000134  POP_TOP
# 000136  POP_TOP
# 000138  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000140  MAKE_FUNCTION 0
# 000142  STORE_NAME 3 (argument_read)
# 000144  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000146  MAKE_FUNCTION 0
# 000148  STORE_NAME 4 (keyword_call)
# 000150  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000152  MAKE_FUNCTION 0
# 000154  STORE_NAME 5 (expanded_call)
# 000156  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000158  MAKE_FUNCTION 0
# 000160  STORE_NAME 6 (unrelated_read)
# 000162  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000164  MAKE_FUNCTION 0
# 000166  STORE_NAME 7 (comprehension_owner)
# 000168  LOAD_CONST 6 (<marshal kind 19, count 0>)
# 000170  MAKE_FUNCTION 0
# 000172  STORE_NAME 8 (generator_owner)
# 000174  LOAD_CONST 0 (None)
# 000176  RETURN_VALUE
# exception table: 29 encoded bytes (validated)
# exception bytes +0: 83 01 3a 03 85 0a 1c 02 8f 0d 3a 03 9c 0f 2b 05
# exception bytes +16: ab 03 3a 03 ba 04 3e 07 c1 01 01 3e 07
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
