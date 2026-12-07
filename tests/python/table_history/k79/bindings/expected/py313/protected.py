# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.13, first line 1; 174 code bytes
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
# 000072  STORE_NAME 3 (protected_return)
# 000074  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000076  MAKE_FUNCTION
# 000078  STORE_NAME 4 (protected_store)
# 000080  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000082  MAKE_FUNCTION
# 000084  STORE_NAME 5 (protected_else)
# 000086  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000088  MAKE_FUNCTION
# 000090  STORE_NAME 6 (protected_bare)
# 000092  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000094  MAKE_FUNCTION
# 000096  STORE_NAME 7 (protected_loop_marker)
# 000098  RETURN_CONST 0 (None)
# 000100  PUSH_EXC_INFO
# 000102  LOAD_NAME 0 (guard)
# 000104  TO_BOOL
# 000112  POP_JUMP_IF_FALSE 8 (to 132)
# 000116  LOAD_NAME 2 (cleanup)
# 000118  PUSH_NULL
# 000120  CALL 0
# 000128  POP_TOP
# 000130  RERAISE 0
# 000132  RERAISE 0
# 000134  COPY 3
# 000136  POP_EXCEPT
# 000138  RERAISE 1
# 000140  PUSH_EXC_INFO
# 000142  WITH_EXCEPT_START
# 000144  TO_BOOL
# 000152  POP_JUMP_IF_TRUE 1 (to 158)
# 000156  RERAISE 2
# 000158  POP_TOP
# 000160  POP_EXCEPT
# 000162  POP_TOP
# 000164  POP_TOP
# 000166  JUMP_BACKWARD_NO_INTERRUPT 50 (to 68)
# 000168  COPY 3
# 000170  POP_EXCEPT
# 000172  RERAISE 1
# exception table: 31 encoded bytes (validated)
# exception bytes +0: 83 01 41 06 03 85 07 32 02 8c 0e 41 06 03 b2 11
# exception bytes +16: 41 03 05 c1 03 03 41 06 03 c1 06 0a 41 14 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected_return(value):
    try:
        return value + 1
    except ValueError:
        return 0
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected_store(value):
    try:
        result = transform(value)
    except ValueError:
        result = value
    return result
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected_else(value):
    try:
        transform(value)
    except ValueError:
        return 0
    else:
        return value + 1
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected_bare(value):
    try:
        return transform(value)
    except:
        return value
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def protected_loop_marker(obj):
    while True:
        try:
            value = obj.next()
        except ValueError:
            continue
        consume(value)
