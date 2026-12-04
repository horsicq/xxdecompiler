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
    else:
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
    # CPython 3.12, first line 39; 146 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (a)
    # 000004  POP_JUMP_IF_FALSE 10 (to 26)
    # 000006  NOP
    # 000008  PUSH_NULL
    # 000010  LOAD_FAST 0 (action)
    # 000012  LOAD_CONST 1 (first)
    # 000014  CALL 1
    # 000022  POP_TOP
    # 000024  RETURN_CONST 0 (None)
    # 000026  LOAD_FAST 2 (b)
    # 000028  POP_JUMP_IF_FALSE 11 (to 52)
    # 000030  LOAD_FAST 3 (c)
    # 000032  POP_JUMP_IF_FALSE 9 (to 52)
    # 000034  PUSH_NULL
    # 000036  LOAD_FAST 0 (action)
    # 000038  LOAD_CONST 2 (second)
    # 000040  CALL 1
    # 000048  POP_TOP
    # 000050  RETURN_CONST 0 (None)
    # 000052  LOAD_FAST 4 (value)
    # 000054  POP_JUMP_IF_NONE 29 (to 114)
    # 000056  LOAD_FAST 1 (a)
    # 000058  POP_JUMP_IF_FALSE 9 (to 78)
    # 000060  PUSH_NULL
    # 000062  LOAD_FAST 0 (action)
    # 000064  LOAD_CONST 3 (third)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  JUMP_FORWARD 10 (to 98)
    # 000078  LOAD_FAST 3 (c)
    # 000080  POP_JUMP_IF_FALSE 8 (to 98)
    # 000082  PUSH_NULL
    # 000084  LOAD_FAST 0 (action)
    # 000086  LOAD_CONST 4 (fourth)
    # 000088  CALL 1
    # 000096  POP_TOP
    # 000098  LOAD_CONST 0 (None)
    # 000100  LOAD_FAST 4 (value)
    # 000102  STORE_ATTR 1 (result)
    # 000112  RETURN_CONST 0 (None)
    # 000114  RETURN_CONST 0 (None)
    # 000116  PUSH_EXC_INFO
    # 000118  LOAD_GLOBAL 0 (ValueError)
    # 000128  CHECK_EXC_MATCH
    # 000130  POP_JUMP_IF_FALSE 3 (to 138)
    # 000132  POP_TOP
    # 000134  POP_EXCEPT
    # 000136  RETURN_CONST 0 (None)
    # 000138  RERAISE 0
    # 000140  COPY 3
    # 000142  POP_EXCEPT
    # 000144  RERAISE 1
    # exception table: 15 encoded bytes (validated)
    # exception bytes +0: 84 08 3a 00 ba 09 41 06 03 c1 05 01 41 06 03
