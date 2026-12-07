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
    # CPython 3.14, first line 13; 146 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (a)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_TRUE 17 (to 52)
    # 000018  NOT_TAKEN
    # 000020  LOAD_FAST_BORROW 1 (b)
    # 000022  TO_BOOL
    # 000030  POP_JUMP_IF_FALSE 19 (to 72)
    # 000034  NOT_TAKEN
    # 000036  LOAD_FAST_BORROW 2 (c)
    # 000038  TO_BOOL
    # 000046  POP_JUMP_IF_FALSE 11 (to 72)
    # 000050  NOT_TAKEN
    # 000052  LOAD_FAST_BORROW 3 (use)
    # 000054  PUSH_NULL
    # 000056  LOAD_FAST_BORROW 0 (a)
    # 000058  CALL 1
    # 000066  POP_TOP
    # 000068  LOAD_FAST_BORROW 0 (a)
    # 000070  RETURN_VALUE
    # 000072  LOAD_FAST_BORROW 3 (use)
    # 000074  PUSH_NULL
    # 000076  LOAD_FAST_BORROW 1 (b)
    # 000078  CALL 1
    # 000086  POP_TOP
    # 000088  NOP
    # 000090  LOAD_FAST_BORROW 0 (a)
    # 000092  RETURN_VALUE
    # 000094  PUSH_EXC_INFO
    # 000096  LOAD_GLOBAL 0 (ValueError)
    # 000106  CHECK_EXC_MATCH
    # 000108  POP_JUMP_IF_FALSE 13 (to 138)
    # 000112  NOT_TAKEN
    # 000114  POP_TOP
    # 000116  LOAD_FAST 3 (use)
    # 000118  PUSH_NULL
    # 000120  LOAD_FAST 2 (c)
    # 000122  CALL 1
    # 000130  POP_TOP
    # 000132  POP_EXCEPT
    # 000134  LOAD_FAST 0 (a)
    # 000136  RETURN_VALUE
    # 000138  RERAISE 0
    # 000140  COPY 3
    # 000142  POP_EXCEPT
    # 000144  RERAISE 1
    # exception table: 31 encoded bytes (validated)
    # exception bytes +0: 82 07 2f 00 8a 07 2f 00 92 07 2f 00 9a 08 2f 00
    # exception bytes +16: a4 08 2f 00 af 13 41 06 03 c1 05 01 41 06 03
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
    # FALLBACK code object 5; creation site recovered; body unavailable
    # finally exit marker requires P8 pending-exit recovery
    ...
    # CPython 3.14, first line 40; 90 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (use)
    # 000006  PUSH_NULL
    # 000008  LOAD_FAST_BORROW 1 (a)
    # 000010  CALL 1
    # 000018  STORE_FAST 2 (value)
    # 000020  NOP
    # 000022  LOAD_FAST 0 (use)
    # 000024  PUSH_NULL
    # 000026  LOAD_FAST 2 (value)
    # 000028  CALL 1
    # 000036  POP_TOP
    # 000038  LOAD_CONST 0 (None)
    # 000040  RETURN_VALUE
    # 000042  PUSH_EXC_INFO
    # 000044  POP_TOP
    # 000046  POP_EXCEPT
    # 000048  LOAD_CONST 0 (None)
    # 000050  RETURN_VALUE
    # 000052  COPY 3
    # 000054  POP_EXCEPT
    # 000056  RERAISE 1
    # 000058  PUSH_EXC_INFO
    # 000060  POP_TOP
    # 000062  LOAD_FAST 0 (use)
    # 000064  PUSH_NULL
    # 000066  LOAD_CONST 0 (None)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  POP_EXCEPT
    # 000080  LOAD_CONST 0 (None)
    # 000082  RETURN_VALUE
    # 000084  COPY 3
    # 000086  POP_EXCEPT
    # 000088  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 08 15 00 8b 08 1d 00 95 02 1a 03 9d 0a 2a 03
def sequential_typed(use, a):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # finally exit marker requires P8 pending-exit recovery
    ...
    # CPython 3.14, first line 51; 122 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (use)
    # 000006  PUSH_NULL
    # 000008  LOAD_FAST_BORROW 1 (a)
    # 000010  CALL 1
    # 000018  STORE_FAST 2 (value)
    # 000020  NOP
    # 000022  LOAD_FAST 0 (use)
    # 000024  PUSH_NULL
    # 000026  LOAD_FAST 2 (value)
    # 000028  CALL 1
    # 000036  STORE_FAST 3 (other)
    # 000038  LOAD_FAST 0 (use)
    # 000040  PUSH_NULL
    # 000042  LOAD_FAST 3 (other)
    # 000044  CALL 1
    # 000052  POP_TOP
    # 000054  LOAD_CONST 0 (None)
    # 000056  RETURN_VALUE
    # 000058  PUSH_EXC_INFO
    # 000060  POP_TOP
    # 000062  POP_EXCEPT
    # 000064  LOAD_CONST 0 (None)
    # 000066  RETURN_VALUE
    # 000068  COPY 3
    # 000070  POP_EXCEPT
    # 000072  RERAISE 1
    # 000074  PUSH_EXC_INFO
    # 000076  LOAD_GLOBAL 0 (ValueError)
    # 000086  LOAD_GLOBAL 2 (TypeError)
    # 000096  BUILD_TUPLE 2
    # 000098  CHECK_EXC_MATCH
    # 000100  POP_JUMP_IF_FALSE 5 (to 114)
    # 000104  NOT_TAKEN
    # 000106  POP_TOP
    # 000108  POP_EXCEPT
    # 000110  LOAD_CONST 0 (None)
    # 000112  RETURN_VALUE
    # 000114  RERAISE 0
    # 000116  COPY 3
    # 000118  POP_EXCEPT
    # 000120  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 08 1d 00 8b 08 25 00 9d 02 22 03 a5 11 3a 03
    # exception bytes +16: b9 01 3a 03
def comparison_with_comprehension(a, b, c, values, use):
    if a or b and c:
        use(a)
    return [value + 1 for value in values]
def comprehension_in_try(values, use):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # 3.14 borrowed-load flags disagree with the recovered statement layout (offset 4)
    ...
    # CPython 3.14, first line 69; 98 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (values)
    # 000006  GET_ITER
    # 000008  LOAD_FAST_AND_CLEAR 2 (value)
    # 000010  SWAP 2
    # 000012  BUILD_LIST 0
    # 000014  SWAP 2
    # 000016  FOR_ITER 10 (to 40)
    # 000020  STORE_FAST_LOAD_FAST 33 (value, use)
    # 000022  PUSH_NULL
    # 000024  LOAD_FAST_BORROW 2 (value)
    # 000026  CALL 1
    # 000034  LIST_APPEND 2
    # 000036  JUMP_BACKWARD 12 (to 16)
    # 000040  END_FOR
    # 000042  POP_ITER
    # 000044  SWAP 2
    # 000046  STORE_FAST 2 (value)
    # 000048  RETURN_VALUE
    # 000050  SWAP 2
    # 000052  POP_TOP
    # 000054  SWAP 2
    # 000056  STORE_FAST 2 (value)
    # 000058  RERAISE 0
    # 000060  PUSH_EXC_INFO
    # 000062  LOAD_GLOBAL 0 (ValueError)
    # 000072  CHECK_EXC_MATCH
    # 000074  POP_JUMP_IF_FALSE 6 (to 90)
    # 000078  NOT_TAKEN
    # 000080  POP_TOP
    # 000082  BUILD_LIST 0
    # 000084  SWAP 2
    # 000086  POP_EXCEPT
    # 000088  RETURN_VALUE
    # 000090  RERAISE 0
    # 000092  COPY 3
    # 000094  POP_EXCEPT
    # 000096  RERAISE 1
    # exception table: 24 encoded bytes (validated)
    # exception bytes +0: 82 04 1e 00 86 10 19 04 96 02 1e 00 99 05 1e 00
    # exception bytes +16: 9e 0d 2e 03 ad 01 2e 03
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
