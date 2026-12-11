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
    # CPython 3.13, first line 50; 94 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (enabled)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_TRUE 16 (to 48)
    # 000016  LOAD_CONST 1 (0)
    # 000018  LOAD_FAST 0 (c)
    # 000020  SWAP 2
    # 000022  COPY 2
    # 000024  COMPARE_OP 58 (bool(<=))
    # 000028  POP_JUMP_IF_FALSE 6 (to 44)
    # 000032  LOAD_CONST 2 (5)
    # 000034  COMPARE_OP 58 (bool(<=))
    # 000038  POP_JUMP_IF_FALSE 14 (to 70)
    # 000042  JUMP_FORWARD 2 (to 48)
    # 000044  POP_TOP
    # 000046  JUMP_FORWARD 11 (to 70)
    # 000048  LOAD_GLOBAL 1 (notify + NULL)
    # 000058  LOAD_FAST 0 (c)
    # 000060  CALL 1
    # 000068  POP_TOP
    # 000070  LOAD_GLOBAL 3 (finish + NULL)
    # 000080  LOAD_FAST 0 (c)
    # 000082  CALL 1
    # 000090  POP_TOP
    # 000092  RETURN_CONST 3 (None)
def near_return(c, enabled):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.13, first line 57; 52 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (enabled)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 17 (to 50)
    # 000016  LOAD_CONST 1 (0)
    # 000018  LOAD_FAST 0 (c)
    # 000020  SWAP 2
    # 000022  COPY 2
    # 000024  COMPARE_OP 58 (bool(<=))
    # 000028  POP_JUMP_IF_FALSE 7 (to 46)
    # 000032  LOAD_CONST 2 (5)
    # 000034  COMPARE_OP 58 (bool(<=))
    # 000038  POP_JUMP_IF_FALSE 4 (to 50)
    # 000042  NOP
    # 000044  RETURN_CONST 3 (1)
    # 000046  POP_TOP
    # 000048  RETURN_CONST 4 (2)
    # 000050  RETURN_CONST 4 (2)
