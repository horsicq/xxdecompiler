# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K95 fixture: a chained-comparison if that ends its enclosing suite.'
def nested(c, enabled):
    if enabled:
        if 0 <= c <= 5:
            notify(c)
    finish(c)
def conjunction(c, enabled):
    if enabled:
        if 0 <= c <= 5:
            notify(c)
    finish(c)
def three_terms(c, enabled):
    if enabled:
        if 0 <= c <= 5:
            if c != 3:
                notify(c)
    finish(c)
def in_loop(items, enabled):
    for c in items:
        if not enabled:
            continue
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
    # CPython 3.12, first line 50; 80 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (enabled)
    # 000004  POP_JUMP_IF_TRUE 14 (to 34)
    # 000006  LOAD_CONST 1 (0)
    # 000008  LOAD_FAST 0 (c)
    # 000010  SWAP 2
    # 000012  COPY 2
    # 000014  COMPARE_OP 26 (<=)
    # 000018  POP_JUMP_IF_FALSE 5 (to 30)
    # 000020  LOAD_CONST 2 (5)
    # 000022  COMPARE_OP 26 (<=)
    # 000026  POP_JUMP_IF_FALSE 14 (to 56)
    # 000028  JUMP_FORWARD 2 (to 34)
    # 000030  POP_TOP
    # 000032  JUMP_FORWARD 11 (to 56)
    # 000034  LOAD_GLOBAL 1 (NULL + notify)
    # 000044  LOAD_FAST 0 (c)
    # 000046  CALL 1
    # 000054  POP_TOP
    # 000056  LOAD_GLOBAL 3 (NULL + finish)
    # 000066  LOAD_FAST 0 (c)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  RETURN_CONST 3 (None)
def near_return(c, enabled):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.12, first line 57; 36 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (enabled)
    # 000004  POP_JUMP_IF_FALSE 14 (to 34)
    # 000006  LOAD_CONST 1 (0)
    # 000008  LOAD_FAST 0 (c)
    # 000010  SWAP 2
    # 000012  COPY 2
    # 000014  COMPARE_OP 26 (<=)
    # 000018  POP_JUMP_IF_FALSE 5 (to 30)
    # 000020  LOAD_CONST 2 (5)
    # 000022  COMPARE_OP 26 (<=)
    # 000026  POP_JUMP_IF_FALSE 3 (to 34)
    # 000028  RETURN_CONST 3 (1)
    # 000030  POP_TOP
    # 000032  RETURN_CONST 4 (2)
    # 000034  RETURN_CONST 4 (2)
