# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.13, first line 1; 180 code bytes
# 000000  RESUME 0
# 000002  LOAD_NAME 0 (guard)
# 000004  BEFORE_WITH
# 000006  POP_TOP
# 000008  NOP
# 000010  LOAD_NAME 1 (action)
# 000012  PUSH_NULL
# 000014  CALL 0
# 000022  POP_TOP
# 000024  LOAD_NAME 0 (guard)
# 000026  TO_BOOL
# 000034  POP_JUMP_IF_FALSE 7 (to 52)
# 000038  LOAD_NAME 2 (cleanup)
# 000040  PUSH_NULL
# 000042  CALL 0
# 000050  POP_TOP
# 000052  LOAD_CONST 0 (None)
# 000054  LOAD_CONST 0 (None)
# 000056  LOAD_CONST 0 (None)
# 000058  CALL 2
# 000066  POP_TOP
# 000068  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000070  MAKE_FUNCTION
# 000072  STORE_NAME 3 (argument_read)
# 000074  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000076  MAKE_FUNCTION
# 000078  STORE_NAME 4 (keyword_call)
# 000080  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000082  MAKE_FUNCTION
# 000084  STORE_NAME 5 (expanded_call)
# 000086  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000088  MAKE_FUNCTION
# 000090  STORE_NAME 6 (unrelated_read)
# 000092  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000094  MAKE_FUNCTION
# 000096  STORE_NAME 7 (comprehension_owner)
# 000098  LOAD_CONST 6 (<marshal kind 19, count 0>)
# 000100  MAKE_FUNCTION
# 000102  STORE_NAME 8 (generator_owner)
# 000104  RETURN_CONST 0 (None)
# 000106  PUSH_EXC_INFO
# 000108  LOAD_NAME 0 (guard)
# 000110  TO_BOOL
# 000118  POP_JUMP_IF_FALSE 8 (to 138)
# 000122  LOAD_NAME 2 (cleanup)
# 000124  PUSH_NULL
# 000126  CALL 0
# 000134  POP_TOP
# 000136  RERAISE 0
# 000138  RERAISE 0
# 000140  COPY 3
# 000142  POP_EXCEPT
# 000144  RERAISE 1
# 000146  PUSH_EXC_INFO
# 000148  WITH_EXCEPT_START
# 000150  TO_BOOL
# 000158  POP_JUMP_IF_TRUE 1 (to 164)
# 000162  RERAISE 2
# 000164  POP_TOP
# 000166  POP_EXCEPT
# 000168  POP_TOP
# 000170  POP_TOP
# 000172  JUMP_BACKWARD_NO_INTERRUPT 53 (to 68)
# 000174  COPY 3
# 000176  POP_EXCEPT
# 000178  RERAISE 1
# exception table: 31 encoded bytes (validated)
# exception bytes +0: 83 01 41 09 03 85 07 35 02 8c 0e 41 09 03 b5 11
# exception bytes +16: 41 06 05 c1 06 03 41 09 03 c1 09 0a 41 17 07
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
