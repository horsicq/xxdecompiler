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
    # CPython 3.12, first line 13; 106 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (a)
    # 000006  POP_JUMP_IF_TRUE 4 (to 16)
    # 000008  LOAD_FAST 1 (b)
    # 000010  POP_JUMP_IF_FALSE 12 (to 36)
    # 000012  LOAD_FAST 2 (c)
    # 000014  POP_JUMP_IF_FALSE 10 (to 36)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 3 (use)
    # 000020  LOAD_FAST 0 (a)
    # 000022  CALL 1
    # 000030  POP_TOP
    # 000032  LOAD_FAST 0 (a)
    # 000034  RETURN_VALUE
    # 000036  PUSH_NULL
    # 000038  LOAD_FAST 3 (use)
    # 000040  LOAD_FAST 1 (b)
    # 000042  CALL 1
    # 000050  POP_TOP
    # 000052  NOP
    # 000054  LOAD_FAST 0 (a)
    # 000056  RETURN_VALUE
    # 000058  PUSH_EXC_INFO
    # 000060  LOAD_GLOBAL 0 (ValueError)
    # 000070  CHECK_EXC_MATCH
    # 000072  POP_JUMP_IF_FALSE 12 (to 98)
    # 000074  POP_TOP
    # 000076  PUSH_NULL
    # 000078  LOAD_FAST 3 (use)
    # 000080  LOAD_FAST 2 (c)
    # 000082  CALL 1
    # 000090  POP_TOP
    # 000092  POP_EXCEPT
    # 000094  LOAD_FAST 0 (a)
    # 000096  RETURN_VALUE
    # 000098  RERAISE 0
    # 000100  COPY 3
    # 000102  POP_EXCEPT
    # 000104  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 0e 1d 00 92 08 1d 00 9d 11 32 03 b1 01 32 03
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
