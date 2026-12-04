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
    # CPython 3.13, first line 39; 200 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (a)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 10 (to 36)
    # 000016  NOP
    # 000018  LOAD_FAST 0 (action)
    # 000020  PUSH_NULL
    # 000022  LOAD_CONST 1 (first)
    # 000024  CALL 1
    # 000032  POP_TOP
    # 000034  RETURN_CONST 0 (None)
    # 000036  LOAD_FAST 2 (b)
    # 000038  TO_BOOL
    # 000046  POP_JUMP_IF_FALSE 16 (to 82)
    # 000050  LOAD_FAST 3 (c)
    # 000052  TO_BOOL
    # 000060  POP_JUMP_IF_FALSE 9 (to 82)
    # 000064  LOAD_FAST 0 (action)
    # 000066  PUSH_NULL
    # 000068  LOAD_CONST 2 (second)
    # 000070  CALL 1
    # 000078  POP_TOP
    # 000080  RETURN_CONST 0 (None)
    # 000082  LOAD_FAST 4 (value)
    # 000084  POP_JUMP_IF_NONE 39 (to 166)
    # 000088  LOAD_FAST 1 (a)
    # 000090  TO_BOOL
    # 000098  POP_JUMP_IF_FALSE 9 (to 120)
    # 000102  LOAD_FAST 0 (action)
    # 000104  PUSH_NULL
    # 000106  LOAD_CONST 3 (third)
    # 000108  CALL 1
    # 000116  POP_TOP
    # 000118  JUMP_FORWARD 15 (to 150)
    # 000120  LOAD_FAST 3 (c)
    # 000122  TO_BOOL
    # 000130  POP_JUMP_IF_FALSE 8 (to 150)
    # 000134  LOAD_FAST 0 (action)
    # 000136  PUSH_NULL
    # 000138  LOAD_CONST 4 (fourth)
    # 000140  CALL 1
    # 000148  POP_TOP
    # 000150  LOAD_CONST 0 (None)
    # 000152  LOAD_FAST 4 (value)
    # 000154  STORE_ATTR 1 (result)
    # 000164  RETURN_CONST 0 (None)
    # 000166  RETURN_CONST 0 (None)
    # 000168  PUSH_EXC_INFO
    # 000170  LOAD_GLOBAL 0 (ValueError)
    # 000180  CHECK_EXC_MATCH
    # 000182  POP_JUMP_IF_FALSE 3 (to 192)
    # 000186  POP_TOP
    # 000188  POP_EXCEPT
    # 000190  RETURN_CONST 0 (None)
    # 000192  RERAISE 0
    # 000194  COPY 3
    # 000196  POP_EXCEPT
    # 000198  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 89 08 41 14 00 c1 14 0a 41 21 03 c1 20 01 41 21
    # exception bytes +16: 03
