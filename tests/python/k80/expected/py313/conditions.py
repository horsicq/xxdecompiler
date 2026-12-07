# INCOMPLETE Python module; marked fallback bodies are not recovered source
def disjunction(a, b, use):
    try:
        if a or b:
            use(a)
    except ValueError:
        use(b)
    return a
def nested_disjunction(a, b, c, use):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # protected exit retains an ambiguous empty else block
    ...
    # CPython 3.13, first line 13; 138 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (a)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_TRUE 14 (to 46)
    # 000018  LOAD_FAST 1 (b)
    # 000020  TO_BOOL
    # 000028  POP_JUMP_IF_FALSE 17 (to 66)
    # 000032  LOAD_FAST 2 (c)
    # 000034  TO_BOOL
    # 000042  POP_JUMP_IF_FALSE 10 (to 66)
    # 000046  LOAD_FAST 3 (use)
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST 0 (a)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  LOAD_FAST 0 (a)
    # 000064  RETURN_VALUE
    # 000066  LOAD_FAST 3 (use)
    # 000068  PUSH_NULL
    # 000070  LOAD_FAST 1 (b)
    # 000072  CALL 1
    # 000080  POP_TOP
    # 000082  NOP
    # 000084  LOAD_FAST 0 (a)
    # 000086  RETURN_VALUE
    # 000088  PUSH_EXC_INFO
    # 000090  LOAD_GLOBAL 0 (ValueError)
    # 000100  CHECK_EXC_MATCH
    # 000102  POP_JUMP_IF_FALSE 12 (to 130)
    # 000106  POP_TOP
    # 000108  LOAD_FAST 3 (use)
    # 000110  PUSH_NULL
    # 000112  LOAD_FAST 2 (c)
    # 000114  CALL 1
    # 000122  POP_TOP
    # 000124  POP_EXCEPT
    # 000126  LOAD_FAST 0 (a)
    # 000128  RETURN_VALUE
    # 000130  RERAISE 0
    # 000132  COPY 3
    # 000134  POP_EXCEPT
    # 000136  RERAISE 1
    # exception table: 19 encoded bytes (validated)
    # exception bytes +0: 82 1d 2c 00 a1 08 2c 00 ac 12 41 02 03 c1 01 01
    # exception bytes +16: 41 02 03
def protected_return(a, b, use):
    try:
        return use(a if b else 9)
    except ValueError:
        return None
def manager_branch(manager, a, b, use):
    with manager:
        if a or b:
            use(a)
        else:
            use(b)
    return a
def sequential_bare(use, a):
    try:
        value = use(a)
    except:
        return None
    try:
        use(value)
    except:
        use(None)
        return None
def sequential_typed(use, a):
    try:
        value = use(a)
    except:
        return None
    try:
        other = use(value)
    except (ValueError, TypeError):
        return None
    else:
        use(other)
        return None
def comparison_with_comprehension(a, b, c, values, use):
    if a or b and c:
        use(a)
    return [value + 1 for value in values]
def comprehension_in_try(values, use):
    try:
        return [use(value) for value in values]
    except ValueError:
        return []
def call_after_comprehension(values, flag, use):
    saved = [value + 1 for value in values]
    return use(saved if flag else None)
def tuple_after_comprehension(values, flag, use):
    saved = {value for value in values}
    return saved, 7 if flag else 8
def protected_identity(a, b, use):
    try:
        return use(a if a is b else b)
    except ValueError:
        return None
def protected_none(a, use):
    try:
        return use(a if a is None else 9)
    except ValueError:
        return None
def protected_ordered(a, b, use):
    try:
        return use(a if a < b else b)
    except ValueError:
        return None
def protected_checked(use, flag):
    if flag:
        value = use()
    try:
        return use(value if flag else None)
    except ValueError:
        return None
