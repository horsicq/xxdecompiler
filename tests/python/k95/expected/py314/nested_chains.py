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
    return None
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
    'Near miss: a chain after "or" keeps its fallback.'
    # FALLBACK code object 7; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.14, first line 50; 102 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 1 (enabled)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_TRUE 19 (to 54)
    # 000016  NOT_TAKEN
    # 000018  LOAD_SMALL_INT 0
    # 000020  LOAD_FAST 0 (c)
    # 000022  SWAP 2
    # 000024  COPY 2
    # 000026  COMPARE_OP 58 (bool(<=))
    # 000030  POP_JUMP_IF_FALSE 8 (to 50)
    # 000034  NOT_TAKEN
    # 000036  LOAD_SMALL_INT 5
    # 000038  COMPARE_OP 58 (bool(<=))
    # 000042  POP_JUMP_IF_FALSE 15 (to 76)
    # 000046  NOT_TAKEN
    # 000048  JUMP_FORWARD 2 (to 54)
    # 000050  POP_TOP
    # 000052  JUMP_FORWARD 11 (to 76)
    # 000054  LOAD_GLOBAL 1 (notify + NULL)
    # 000064  LOAD_FAST_BORROW 0 (c)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  LOAD_GLOBAL 3 (finish + NULL)
    # 000086  LOAD_FAST_BORROW 0 (c)
    # 000088  CALL 1
    # 000096  POP_TOP
    # 000098  LOAD_CONST 1 (None)
    # 000100  RETURN_VALUE
def near_return(c, enabled):
    'Near miss: the nested suite returns.'
    # FALLBACK code object 8; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.14, first line 57; 64 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 1 (enabled)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 22 (to 60)
    # 000016  NOT_TAKEN
    # 000018  LOAD_SMALL_INT 0
    # 000020  LOAD_FAST 0 (c)
    # 000022  SWAP 2
    # 000024  COPY 2
    # 000026  COMPARE_OP 58 (bool(<=))
    # 000030  POP_JUMP_IF_FALSE 10 (to 54)
    # 000034  NOT_TAKEN
    # 000036  LOAD_SMALL_INT 5
    # 000038  COMPARE_OP 58 (bool(<=))
    # 000042  POP_JUMP_IF_FALSE 7 (to 60)
    # 000046  NOT_TAKEN
    # 000048  NOP
    # 000050  LOAD_SMALL_INT 1
    # 000052  RETURN_VALUE
    # 000054  POP_TOP
    # 000056  LOAD_SMALL_INT 2
    # 000058  RETURN_VALUE
    # 000060  LOAD_SMALL_INT 2
    # 000062  RETURN_VALUE
