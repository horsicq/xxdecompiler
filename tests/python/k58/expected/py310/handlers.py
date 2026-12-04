# INCOMPLETE Python module; marked fallback bodies are not recovered source
def classify_handler(action, value):
    try:
        action(value)
    except ValueError:
        if value == 1:
            action('one')
        elif value == 2:
            action('two')
        else:
            action('other')
        action('done')
    return value
def compound_handler(action, a, b, c):
    try:
        action()
    except ValueError:
        if not a or (not b or not c):
            action('yes')
        else:
            action('no')
        action('done')
    return a
def handler_for(action, values):
    try:
        action()
    except ValueError:
        for value in values:
            if value:
                action(value)
                continue
            action(None)
        action('done')
    return values
def handler_named(action, value):
    try:
        action()
    except ValueError as problem:
        if value:
            action(problem)
        elif action('retry'):
            action('retrying')
        else:
            action('skip')
        action('done')
    return value
def handler_continue(action, values):
    for value in values:
        try:
            action(value)
        except ValueError:
            if value:
                action('again')
                continue
            action('done')
            continue
    return values
def handler_two(action, a, b, c):
    try:
        action()
    except ValueError:
        if a and b or c:
            action('first')
        action('end')
    except TypeError:
        if a or b and c:
            action('second')
        action('end')
    return a
def compound_named(action, a, b, c):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 76; 90 code bytes
    # 000000  SETUP_FINALLY 6 (to 14)
    # 000002  LOAD_FAST 0 (action)
    # 000004  CALL_FUNCTION 0
    # 000006  POP_TOP
    # 000008  POP_BLOCK
    # 000010  LOAD_FAST 1 (a)
    # 000012  RETURN_VALUE
    # 000014  DUP_TOP
    # 000016  LOAD_GLOBAL 0 (ValueError)
    # 000018  JUMP_IF_NOT_EXC_MATCH 44 (to 88)
    # 000020  POP_TOP
    # 000022  STORE_FAST 4 (problem)
    # 000024  POP_TOP
    # 000026  SETUP_FINALLY 26 (to 80)
    # 000028  LOAD_FAST 1 (a)
    # 000030  POP_JUMP_IF_FALSE 20 (to 40)
    # 000032  LOAD_FAST 2 (b)
    # 000034  POP_JUMP_IF_FALSE 20 (to 40)
    # 000036  LOAD_FAST 3 (c)
    # 000038  POP_JUMP_IF_TRUE 25 (to 50)
    # 000040  LOAD_FAST 0 (action)
    # 000042  LOAD_FAST 4 (problem)
    # 000044  CALL_FUNCTION 1
    # 000046  POP_TOP
    # 000048  JUMP_FORWARD 4 (to 58)
    # 000050  LOAD_FAST 0 (action)
    # 000052  LOAD_CONST 0 (None)
    # 000054  CALL_FUNCTION 1
    # 000056  POP_TOP
    # 000058  LOAD_FAST 0 (action)
    # 000060  LOAD_CONST 1 (done)
    # 000062  CALL_FUNCTION 1
    # 000064  POP_TOP
    # 000066  POP_BLOCK
    # 000068  POP_EXCEPT
    # 000070  LOAD_CONST 0 (None)
    # 000072  STORE_FAST 4 (problem)
    # 000074  DELETE_FAST 4 (problem)
    # 000076  LOAD_FAST 1 (a)
    # 000078  RETURN_VALUE
    # 000080  LOAD_CONST 0 (None)
    # 000082  STORE_FAST 4 (problem)
    # 000084  DELETE_FAST 4 (problem)
    # 000086  RERAISE 1
    # 000088  RERAISE 0
