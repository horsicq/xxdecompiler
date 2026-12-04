# INCOMPLETE Python module; marked fallback bodies are not recovered source
def try_branch(action, ready):
    if ready:
        try:
            action('try')
        except ValueError:
            action('recover')
    else:
        action('else')
def with_branch(action, manager, ready):
    if ready:
        with manager:
            action('with')
    else:
        action('else')
def explicit_none(action, ready):
    if ready:
        try:
            action('try')
        except ValueError:
            action('recover')
        return None
    action('after')
def nested_branch(action, ready, choice):
    if ready:
        action('first')
        try:
            action('try')
        except ValueError:
            if choice:
                action('recover')
                return None
            return None
        else:
            return None
    action('else')
def cloned_else_tail(action, a, b, c, value):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # implicit None continuation crosses an unproven protected branch
    ...
    # CPython 3.11, first line 39; 182 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (a)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 31 (to 68)
    # 000006  NOP
    # 000008  PUSH_NULL
    # 000010  LOAD_FAST 0 (action)
    # 000012  LOAD_CONST 1 (first)
    # 000014  PRECALL 1
    # 000018  CALL 1
    # 000028  POP_TOP
    # 000030  LOAD_CONST 0 (None)
    # 000032  RETURN_VALUE
    # 000034  PUSH_EXC_INFO
    # 000036  LOAD_GLOBAL 0 (ValueError)
    # 000048  CHECK_EXC_MATCH
    # 000050  POP_JUMP_FORWARD_IF_FALSE 4 (to 60)
    # 000052  POP_TOP
    # 000054  POP_EXCEPT
    # 000056  LOAD_CONST 0 (None)
    # 000058  RETURN_VALUE
    # 000060  RERAISE 0
    # 000062  COPY 3
    # 000064  POP_EXCEPT
    # 000066  RERAISE 1
    # 000068  LOAD_FAST 2 (b)
    # 000070  POP_JUMP_FORWARD_IF_FALSE 15 (to 102)
    # 000072  LOAD_FAST 3 (c)
    # 000074  POP_JUMP_FORWARD_IF_FALSE 13 (to 102)
    # 000076  PUSH_NULL
    # 000078  LOAD_FAST 0 (action)
    # 000080  LOAD_CONST 2 (second)
    # 000082  PRECALL 1
    # 000086  CALL 1
    # 000096  POP_TOP
    # 000098  LOAD_CONST 0 (None)
    # 000100  RETURN_VALUE
    # 000102  LOAD_FAST 4 (value)
    # 000104  POP_JUMP_FORWARD_IF_NONE 36 (to 178)
    # 000106  LOAD_FAST 1 (a)
    # 000108  POP_JUMP_FORWARD_IF_FALSE 12 (to 134)
    # 000110  PUSH_NULL
    # 000112  LOAD_FAST 0 (action)
    # 000114  LOAD_CONST 3 (third)
    # 000116  PRECALL 1
    # 000120  CALL 1
    # 000130  POP_TOP
    # 000132  JUMP_FORWARD 13 (to 160)
    # 000134  LOAD_FAST 3 (c)
    # 000136  POP_JUMP_FORWARD_IF_FALSE 11 (to 160)
    # 000138  PUSH_NULL
    # 000140  LOAD_FAST 0 (action)
    # 000142  LOAD_CONST 4 (fourth)
    # 000144  PRECALL 1
    # 000148  CALL 1
    # 000158  POP_TOP
    # 000160  LOAD_CONST 0 (None)
    # 000162  LOAD_FAST 4 (value)
    # 000164  STORE_ATTR 1 (result)
    # 000174  LOAD_CONST 0 (None)
    # 000176  RETURN_VALUE
    # 000178  LOAD_CONST 0 (None)
    # 000180  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 84 0b 11 00 91 0a 1f 03 9e 01 1f 03
