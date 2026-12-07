# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Handler block placement, try-end markers and else/continuation ownership.\x0a\x0aCompile-only fixture: nothing here is executed by the tests.\x0a'
def pop_until_live(queue):
    while True:
        try:
            item = queue.pop()
        except KeyError:
            raise KeyError('empty') from None
        if item is not None:
            return item
def drain(queue, effect):
    while True:
        try:
            item = queue.get()
        except LookupError:
            return None
        if item is not None:
            effect(item)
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
    line = 0
    while True:
        try:
            for index in range(line, line + view.size):
                show(view.lines[index])
        except IndexError:
            return None
        line += view.size
        if show(prompt):
            return None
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
