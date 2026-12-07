# INCOMPLETE Python module; marked fallback bodies are not recovered source
def disjunction(a, b, use):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 4; 58 code bytes
    # 000000  SETUP_FINALLY 14 (to 30)
    # 000002  LOAD_FAST 0 (a)
    # 000004  POP_JUMP_IF_TRUE 5 (to 10)
    # 000006  LOAD_FAST 1 (b)
    # 000008  POP_JUMP_IF_FALSE 12 (to 24)
    # 000010  LOAD_FAST 2 (use)
    # 000012  LOAD_FAST 0 (a)
    # 000014  CALL_FUNCTION 1
    # 000016  POP_TOP
    # 000018  POP_BLOCK
    # 000020  LOAD_FAST 0 (a)
    # 000022  RETURN_VALUE
    # 000024  POP_BLOCK
    # 000026  LOAD_FAST 0 (a)
    # 000028  RETURN_VALUE
    # 000030  DUP_TOP
    # 000032  LOAD_GLOBAL 0 (ValueError)
    # 000034  JUMP_IF_NOT_EXC_MATCH 28 (to 56)
    # 000036  POP_TOP
    # 000038  POP_TOP
    # 000040  POP_TOP
    # 000042  LOAD_FAST 2 (use)
    # 000044  LOAD_FAST 1 (b)
    # 000046  CALL_FUNCTION 1
    # 000048  POP_TOP
    # 000050  POP_EXCEPT
    # 000052  LOAD_FAST 0 (a)
    # 000054  RETURN_VALUE
    # 000056  RERAISE 0
def nested_disjunction(a, b, c, use):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 13; 70 code bytes
    # 000000  SETUP_FINALLY 20 (to 42)
    # 000002  LOAD_FAST 0 (a)
    # 000004  POP_JUMP_IF_TRUE 7 (to 14)
    # 000006  LOAD_FAST 1 (b)
    # 000008  POP_JUMP_IF_FALSE 14 (to 28)
    # 000010  LOAD_FAST 2 (c)
    # 000012  POP_JUMP_IF_FALSE 14 (to 28)
    # 000014  LOAD_FAST 3 (use)
    # 000016  LOAD_FAST 0 (a)
    # 000018  CALL_FUNCTION 1
    # 000020  POP_TOP
    # 000022  POP_BLOCK
    # 000024  LOAD_FAST 0 (a)
    # 000026  RETURN_VALUE
    # 000028  LOAD_FAST 3 (use)
    # 000030  LOAD_FAST 1 (b)
    # 000032  CALL_FUNCTION 1
    # 000034  POP_TOP
    # 000036  POP_BLOCK
    # 000038  LOAD_FAST 0 (a)
    # 000040  RETURN_VALUE
    # 000042  DUP_TOP
    # 000044  LOAD_GLOBAL 0 (ValueError)
    # 000046  JUMP_IF_NOT_EXC_MATCH 34 (to 68)
    # 000048  POP_TOP
    # 000050  POP_TOP
    # 000052  POP_TOP
    # 000054  LOAD_FAST 3 (use)
    # 000056  LOAD_FAST 2 (c)
    # 000058  CALL_FUNCTION 1
    # 000060  POP_TOP
    # 000062  POP_EXCEPT
    # 000064  LOAD_FAST 0 (a)
    # 000066  RETURN_VALUE
    # 000068  RERAISE 0
def protected_return(a, b, use):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 24; 44 code bytes
    # 000000  SETUP_FINALLY 11 (to 24)
    # 000002  LOAD_FAST 2 (use)
    # 000004  LOAD_FAST 1 (b)
    # 000006  POP_JUMP_IF_FALSE 8 (to 16)
    # 000008  LOAD_FAST 0 (a)
    # 000010  CALL_FUNCTION 1
    # 000012  POP_BLOCK
    # 000014  RETURN_VALUE
    # 000016  LOAD_CONST 1 (9)
    # 000018  CALL_FUNCTION 1
    # 000020  POP_BLOCK
    # 000022  RETURN_VALUE
    # 000024  DUP_TOP
    # 000026  LOAD_GLOBAL 0 (ValueError)
    # 000028  JUMP_IF_NOT_EXC_MATCH 21 (to 42)
    # 000030  POP_TOP
    # 000032  POP_TOP
    # 000034  POP_TOP
    # 000036  POP_EXCEPT
    # 000038  LOAD_CONST 0 (None)
    # 000040  RETURN_VALUE
    # 000042  RERAISE 0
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
        pass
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
    # FALLBACK code object 15; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 86; 48 code bytes
    # 000000  SETUP_FINALLY 13 (to 28)
    # 000002  LOAD_FAST 2 (use)
    # 000004  LOAD_FAST 0 (a)
    # 000006  LOAD_FAST 1 (b)
    # 000008  IS_OP 0
    # 000010  POP_JUMP_IF_FALSE 10 (to 20)
    # 000012  LOAD_FAST 0 (a)
    # 000014  CALL_FUNCTION 1
    # 000016  POP_BLOCK
    # 000018  RETURN_VALUE
    # 000020  LOAD_FAST 1 (b)
    # 000022  CALL_FUNCTION 1
    # 000024  POP_BLOCK
    # 000026  RETURN_VALUE
    # 000028  DUP_TOP
    # 000030  LOAD_GLOBAL 0 (ValueError)
    # 000032  JUMP_IF_NOT_EXC_MATCH 23 (to 46)
    # 000034  POP_TOP
    # 000036  POP_TOP
    # 000038  POP_TOP
    # 000040  POP_EXCEPT
    # 000042  LOAD_CONST 0 (None)
    # 000044  RETURN_VALUE
    # 000046  RERAISE 0
def protected_none(a, use):
    # FALLBACK code object 16; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 93; 48 code bytes
    # 000000  SETUP_FINALLY 13 (to 28)
    # 000002  LOAD_FAST 1 (use)
    # 000004  LOAD_FAST 0 (a)
    # 000006  LOAD_CONST 0 (None)
    # 000008  IS_OP 0
    # 000010  POP_JUMP_IF_FALSE 10 (to 20)
    # 000012  LOAD_FAST 0 (a)
    # 000014  CALL_FUNCTION 1
    # 000016  POP_BLOCK
    # 000018  RETURN_VALUE
    # 000020  LOAD_CONST 1 (9)
    # 000022  CALL_FUNCTION 1
    # 000024  POP_BLOCK
    # 000026  RETURN_VALUE
    # 000028  DUP_TOP
    # 000030  LOAD_GLOBAL 0 (ValueError)
    # 000032  JUMP_IF_NOT_EXC_MATCH 23 (to 46)
    # 000034  POP_TOP
    # 000036  POP_TOP
    # 000038  POP_TOP
    # 000040  POP_EXCEPT
    # 000042  LOAD_CONST 0 (None)
    # 000044  RETURN_VALUE
    # 000046  RERAISE 0
def protected_ordered(a, b, use):
    # FALLBACK code object 17; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 100; 48 code bytes
    # 000000  SETUP_FINALLY 13 (to 28)
    # 000002  LOAD_FAST 2 (use)
    # 000004  LOAD_FAST 0 (a)
    # 000006  LOAD_FAST 1 (b)
    # 000008  COMPARE_OP 0 (<)
    # 000010  POP_JUMP_IF_FALSE 10 (to 20)
    # 000012  LOAD_FAST 0 (a)
    # 000014  CALL_FUNCTION 1
    # 000016  POP_BLOCK
    # 000018  RETURN_VALUE
    # 000020  LOAD_FAST 1 (b)
    # 000022  CALL_FUNCTION 1
    # 000024  POP_BLOCK
    # 000026  RETURN_VALUE
    # 000028  DUP_TOP
    # 000030  LOAD_GLOBAL 0 (ValueError)
    # 000032  JUMP_IF_NOT_EXC_MATCH 23 (to 46)
    # 000034  POP_TOP
    # 000036  POP_TOP
    # 000038  POP_TOP
    # 000040  POP_EXCEPT
    # 000042  LOAD_CONST 0 (None)
    # 000044  RETURN_VALUE
    # 000046  RERAISE 0
def protected_checked(use, flag):
    # FALLBACK code object 18; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 107; 54 code bytes
    # 000000  LOAD_FAST 1 (flag)
    # 000002  POP_JUMP_IF_FALSE 5 (to 10)
    # 000004  LOAD_FAST 0 (use)
    # 000006  CALL_FUNCTION 0
    # 000008  STORE_FAST 2 (value)
    # 000010  SETUP_FINALLY 11 (to 34)
    # 000012  LOAD_FAST 0 (use)
    # 000014  LOAD_FAST 1 (flag)
    # 000016  POP_JUMP_IF_FALSE 13 (to 26)
    # 000018  LOAD_FAST 2 (value)
    # 000020  CALL_FUNCTION 1
    # 000022  POP_BLOCK
    # 000024  RETURN_VALUE
    # 000026  LOAD_CONST 0 (None)
    # 000028  CALL_FUNCTION 1
    # 000030  POP_BLOCK
    # 000032  RETURN_VALUE
    # 000034  DUP_TOP
    # 000036  LOAD_GLOBAL 0 (ValueError)
    # 000038  JUMP_IF_NOT_EXC_MATCH 26 (to 52)
    # 000040  POP_TOP
    # 000042  POP_TOP
    # 000044  POP_TOP
    # 000046  POP_EXCEPT
    # 000048  LOAD_CONST 0 (None)
    # 000050  RETURN_VALUE
    # 000052  RERAISE 0
