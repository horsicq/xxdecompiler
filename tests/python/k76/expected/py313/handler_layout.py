# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Handler block placement, try-end markers and else/continuation ownership.\x0a\x0aCompile-only fixture: nothing here is executed by the tests.\x0a'
def pop_until_live(queue):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.13, first line 9; 104 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (queue)
    # 000008  LOAD_ATTR 1 (pop + NULL|self)
    # 000028  CALL 0
    # 000036  STORE_FAST 1 (item)
    # 000038  LOAD_FAST 1 (item)
    # 000040  POP_JUMP_IF_NONE 2 (to 48)
    # 000044  LOAD_FAST 1 (item)
    # 000046  RETURN_VALUE
    # 000048  JUMP_BACKWARD 24 (to 4)
    # 000052  PUSH_EXC_INFO
    # 000054  LOAD_GLOBAL 2 (KeyError)
    # 000064  CHECK_EXC_MATCH
    # 000066  POP_JUMP_IF_FALSE 13 (to 96)
    # 000070  POP_TOP
    # 000072  LOAD_GLOBAL 3 (KeyError + NULL)
    # 000082  LOAD_CONST 1 (empty)
    # 000084  CALL 1
    # 000092  LOAD_CONST 0 (None)
    # 000094  RAISE_VARARGS 2
    # 000096  RERAISE 0
    # 000098  COPY 3
    # 000100  POP_EXCEPT
    # 000102  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 83 10 1a 00 9a 17 31 03
def drain(queue, effect):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.13, first line 19; 96 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (queue)
    # 000008  LOAD_ATTR 1 (get + NULL|self)
    # 000028  CALL 0
    # 000036  STORE_FAST 2 (item)
    # 000038  LOAD_FAST 2 (item)
    # 000040  POP_JUMP_IF_NONE 8 (to 60)
    # 000044  LOAD_FAST 1 (effect)
    # 000046  PUSH_NULL
    # 000048  LOAD_FAST 2 (item)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  JUMP_BACKWARD 30 (to 4)
    # 000064  PUSH_EXC_INFO
    # 000066  LOAD_GLOBAL 2 (LookupError)
    # 000076  CHECK_EXC_MATCH
    # 000078  POP_JUMP_IF_FALSE 3 (to 88)
    # 000082  POP_TOP
    # 000084  POP_EXCEPT
    # 000086  RETURN_CONST 0 (None)
    # 000088  RERAISE 0
    # 000090  COPY 3
    # 000092  POP_EXCEPT
    # 000094  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 10 20 00 a0 0a 2d 03 ac 01 2d 03
def drain_else(queue, effect):
    while True:
        try:
            item = queue.get()
        except LookupError:
            return None
        effect(item)
def drain_then_leave(queue, effect):
    while True:
        try:
            item = queue.get()
        except LookupError:
            return 3
        effect(item)
def pages(view, show, prompt):
    line = 0
    while True:
        try:
            for index in range(line, line + view.size):
                show(view.lines[index])
        except IndexError:
            break
        line += view.size
        if show(prompt):
            break
    show(line)
    return 5
def pages_else(view, show, prompt):
    line = 0
    while True:
        try:
            for index in range(line, line + view.size):
                show(view.lines[index])
        except IndexError:
            break
        line += view.size
        if show(prompt):
            break
        pass
    show(line)
    return 5
def pages_return(view, show, prompt):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.13, first line 80; 206 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_CONST 1 (0)
    # 000004  STORE_FAST 3 (line)
    # 000006  NOP
    # 000008  NOP
    # 000010  LOAD_GLOBAL 1 (range + NULL)
    # 000020  LOAD_FAST_LOAD_FAST 51 (line, line)
    # 000022  LOAD_FAST 0 (view)
    # 000024  LOAD_ATTR 2 (size)
    # 000044  BINARY_OP 0 (+)
    # 000048  CALL 2
    # 000056  GET_ITER
    # 000058  FOR_ITER 24 (to 110)
    # 000062  STORE_FAST 4 (index)
    # 000064  LOAD_FAST 1 (show)
    # 000066  PUSH_NULL
    # 000068  LOAD_FAST 0 (view)
    # 000070  LOAD_ATTR 4 (lines)
    # 000090  LOAD_FAST 4 (index)
    # 000092  BINARY_SUBSCR
    # 000096  CALL 1
    # 000104  POP_TOP
    # 000106  JUMP_BACKWARD 26 (to 58)
    # 000110  END_FOR
    # 000112  POP_TOP
    # 000114  LOAD_FAST_LOAD_FAST 48 (line, view)
    # 000116  LOAD_ATTR 2 (size)
    # 000136  BINARY_OP 13 (+=)
    # 000140  STORE_FAST 3 (line)
    # 000142  LOAD_FAST 1 (show)
    # 000144  PUSH_NULL
    # 000146  LOAD_FAST 2 (prompt)
    # 000148  CALL 1
    # 000156  TO_BOOL
    # 000164  POP_JUMP_IF_FALSE 1 (to 170)
    # 000168  RETURN_CONST 0 (None)
    # 000170  JUMP_BACKWARD 83 (to 8)
    # 000174  PUSH_EXC_INFO
    # 000176  LOAD_GLOBAL 6 (IndexError)
    # 000186  CHECK_EXC_MATCH
    # 000188  POP_JUMP_IF_FALSE 3 (to 198)
    # 000192  POP_TOP
    # 000194  POP_EXCEPT
    # 000196  RETURN_CONST 0 (None)
    # 000198  RERAISE 0
    # 000200  COPY 3
    # 000202  POP_EXCEPT
    # 000204  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 85 34 41 17 00 c1 17 0a 41 24 03 c1 23 01 41 24
    # exception bytes +16: 03
def rows(view, show, starts):
    for line in starts:
        try:
            for index in range(line, line + view.size):
                show(view.lines[index])
        except IndexError:
            return None
        if not show(line):
            continue
        return None
def source_pass_after_try(view, show):
    try:
        show(view)
    except IndexError:
        return 1
    pass
    show(2)
    return 3
def continuation_comprehension(items, first, second):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # inlined comprehension in try continuation has unproven cleanup placement
    ...
    # CPython 3.13, first line 114; 132 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 1 (first)
    # 000006  PUSH_NULL
    # 000008  LOAD_CONST 1 (0)
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  LOAD_FAST 0 (items)
    # 000022  GET_ITER
    # 000024  LOAD_FAST_AND_CLEAR 3 (item)
    # 000026  SWAP 2
    # 000028  BUILD_LIST 0
    # 000030  SWAP 2
    # 000032  GET_ITER
    # 000034  FOR_ITER 13 (to 64)
    # 000038  STORE_FAST_LOAD_FAST 51 (item, item)
    # 000040  TO_BOOL
    # 000048  POP_JUMP_IF_TRUE 2 (to 56)
    # 000052  JUMP_BACKWARD 11 (to 34)
    # 000056  LOAD_FAST 3 (item)
    # 000058  LIST_APPEND 2
    # 000060  JUMP_BACKWARD 15 (to 34)
    # 000064  END_FOR
    # 000066  POP_TOP
    # 000068  STORE_FAST 4 (kept)
    # 000070  STORE_FAST 3 (item)
    # 000072  RETURN_CONST 3 (9)
    # 000074  PUSH_EXC_INFO
    # 000076  LOAD_GLOBAL 0 (ValueError)
    # 000086  CHECK_EXC_MATCH
    # 000088  POP_JUMP_IF_FALSE 11 (to 114)
    # 000092  POP_TOP
    # 000094  LOAD_FAST 2 (second)
    # 000096  PUSH_NULL
    # 000098  LOAD_CONST 2 (1)
    # 000100  CALL 1
    # 000108  POP_TOP
    # 000110  POP_EXCEPT
    # 000112  RETURN_CONST 3 (9)
    # 000114  RERAISE 0
    # 000116  COPY 3
    # 000118  POP_EXCEPT
    # 000120  RERAISE 1
    # 000122  SWAP 2
    # 000124  POP_TOP
    # 000126  SWAP 2
    # 000128  STORE_FAST 3 (item)
    # 000130  RERAISE 0
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 08 25 00 8e 0a 3d 04 9c 06 3d 04 a5 12 3a 03
    # exception bytes +16: b9 01 3a 03
