# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.10, first line 1; 124 code bytes
# 000000  LOAD_NAME 0 (guard)
# 000002  SETUP_WITH 26 (to 56)
# 000004  POP_TOP
# 000006  SETUP_FINALLY 10 (to 28)
# 000008  LOAD_NAME 1 (action)
# 000010  CALL_FUNCTION 0
# 000012  POP_TOP
# 000014  POP_BLOCK
# 000016  LOAD_NAME 0 (guard)
# 000018  POP_JUMP_IF_FALSE 13 (to 26)
# 000020  LOAD_NAME 2 (cleanup)
# 000022  CALL_FUNCTION 0
# 000024  POP_TOP
# 000026  JUMP_FORWARD 7 (to 42)
# 000028  LOAD_NAME 0 (guard)
# 000030  POP_JUMP_IF_FALSE 20 (to 40)
# 000032  LOAD_NAME 2 (cleanup)
# 000034  CALL_FUNCTION 0
# 000036  POP_TOP
# 000038  RERAISE 0
# 000040  RERAISE 0
# 000042  POP_BLOCK
# 000044  LOAD_CONST 0 (None)
# 000046  DUP_TOP
# 000048  DUP_TOP
# 000050  CALL_FUNCTION 3
# 000052  POP_TOP
# 000054  JUMP_FORWARD 8 (to 72)
# 000056  WITH_EXCEPT_START
# 000058  POP_JUMP_IF_TRUE 31 (to 62)
# 000060  RERAISE 1
# 000062  POP_TOP
# 000064  POP_TOP
# 000066  POP_TOP
# 000068  POP_EXCEPT
# 000070  POP_TOP
# 000072  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000074  LOAD_CONST 2 (argument_read)
# 000076  MAKE_FUNCTION 0
# 000078  STORE_NAME 3 (argument_read)
# 000080  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000082  LOAD_CONST 4 (keyword_call)
# 000084  MAKE_FUNCTION 0
# 000086  STORE_NAME 4 (keyword_call)
# 000088  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000090  LOAD_CONST 6 (expanded_call)
# 000092  MAKE_FUNCTION 0
# 000094  STORE_NAME 5 (expanded_call)
# 000096  LOAD_CONST 7 (<marshal kind 19, count 0>)
# 000098  LOAD_CONST 8 (unrelated_read)
# 000100  MAKE_FUNCTION 0
# 000102  STORE_NAME 6 (unrelated_read)
# 000104  LOAD_CONST 9 (<marshal kind 19, count 0>)
# 000106  LOAD_CONST 10 (comprehension_owner)
# 000108  MAKE_FUNCTION 0
# 000110  STORE_NAME 7 (comprehension_owner)
# 000112  LOAD_CONST 11 (<marshal kind 19, count 0>)
# 000114  LOAD_CONST 12 (generator_owner)
# 000116  MAKE_FUNCTION 0
# 000118  STORE_NAME 8 (generator_owner)
# 000120  LOAD_CONST 0 (None)
# 000122  RETURN_VALUE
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
