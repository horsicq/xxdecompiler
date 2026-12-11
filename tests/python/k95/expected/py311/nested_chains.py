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
    elif c:
        finish(c)
    return 3
def near_disjunction(c, enabled):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.11, first line 50; 102 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (enabled)
    # 000004  POP_JUMP_FORWARD_IF_TRUE 16 (to 38)
    # 000006  LOAD_CONST 1 (0)
    # 000008  LOAD_FAST 0 (c)
    # 000010  SWAP 2
    # 000012  COPY 2
    # 000014  COMPARE_OP 1 (<=)
    # 000020  POP_JUMP_FORWARD_IF_FALSE 6 (to 34)
    # 000022  LOAD_CONST 2 (5)
    # 000024  COMPARE_OP 1 (<=)
    # 000030  POP_JUMP_FORWARD_IF_FALSE 18 (to 68)
    # 000032  JUMP_FORWARD 2 (to 38)
    # 000034  POP_TOP
    # 000036  JUMP_FORWARD 15 (to 68)
    # 000038  LOAD_GLOBAL 1 (NULL + notify)
    # 000050  LOAD_FAST 0 (c)
    # 000052  PRECALL 1
    # 000056  CALL 1
    # 000066  POP_TOP
    # 000068  LOAD_GLOBAL 3 (NULL + finish)
    # 000080  LOAD_FAST 0 (c)
    # 000082  PRECALL 1
    # 000086  CALL 1
    # 000096  POP_TOP
    # 000098  LOAD_CONST 3 (None)
    # 000100  RETURN_VALUE
def near_return(c, enabled):
    'Near miss: the nested suite returns.'
    if enabled:
        if 0 <= c <= 5:
            return 1
    return 2
