# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K95 fixture: a chained-comparison if that ends its enclosing suite.'
def nested(c, enabled):
    if enabled:
        if 0 <= c <= 5:
            notify(c)
    finish(c)
    return None
def conjunction(c, enabled):
    if enabled:
        if 0 <= c <= 5:
            notify(c)
    finish(c)
    return None
def three_terms(c, enabled):
    if enabled:
        if 0 <= c <= 5:
            if c != 3:
                notify(c)
    finish(c)
    return None
def in_loop(items, enabled):
    for c in items:
        if enabled:
            if 0 <= c <= 5:
                notify(c)
    finish(items)
    return None
def in_while(c, node):
    while node:
        if 0 <= c <= 5:
            notify(c)
        node = node.next
def elif_arm(c, enabled):
    if enabled:
        count = 1
        if 0 <= c <= 5:
            notify(c)
        return 3
    if c:
        finish(c)
    return 3
def near_disjunction(c, enabled):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.10, first line 50; 48 code bytes
    # 000000  LOAD_FAST 1 (enabled)
    # 000002  POP_JUMP_IF_TRUE 14 (to 28)
    # 000004  LOAD_CONST 1 (0)
    # 000006  LOAD_FAST 0 (c)
    # 000008  DUP_TOP
    # 000010  ROT_THREE
    # 000012  COMPARE_OP 1 (<=)
    # 000014  POP_JUMP_IF_FALSE 12 (to 24)
    # 000016  LOAD_CONST 2 (5)
    # 000018  COMPARE_OP 1 (<=)
    # 000020  POP_JUMP_IF_FALSE 18 (to 36)
    # 000022  JUMP_FORWARD 2 (to 28)
    # 000024  POP_TOP
    # 000026  JUMP_FORWARD 4 (to 36)
    # 000028  LOAD_GLOBAL 0 (notify)
    # 000030  LOAD_FAST 0 (c)
    # 000032  CALL_FUNCTION 1
    # 000034  POP_TOP
    # 000036  LOAD_GLOBAL 1 (finish)
    # 000038  LOAD_FAST 0 (c)
    # 000040  CALL_FUNCTION 1
    # 000042  POP_TOP
    # 000044  LOAD_CONST 3 (None)
    # 000046  RETURN_VALUE
def near_return(c, enabled):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.10, first line 57; 36 code bytes
    # 000000  LOAD_FAST 1 (enabled)
    # 000002  POP_JUMP_IF_FALSE 16 (to 32)
    # 000004  LOAD_CONST 1 (0)
    # 000006  LOAD_FAST 0 (c)
    # 000008  DUP_TOP
    # 000010  ROT_THREE
    # 000012  COMPARE_OP 1 (<=)
    # 000014  POP_JUMP_IF_FALSE 13 (to 26)
    # 000016  LOAD_CONST 2 (5)
    # 000018  COMPARE_OP 1 (<=)
    # 000020  POP_JUMP_IF_FALSE 16 (to 32)
    # 000022  LOAD_CONST 3 (1)
    # 000024  RETURN_VALUE
    # 000026  POP_TOP
    # 000028  LOAD_CONST 4 (2)
    # 000030  RETURN_VALUE
    # 000032  LOAD_CONST 4 (2)
    # 000034  RETURN_VALUE
