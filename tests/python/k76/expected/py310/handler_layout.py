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
    while 1:
        try:
            item = queue.get()
        except LookupError:
            return 3
        effect(item)
def pages(view, show, prompt):
    line = 0
    while 1:
        try:
            for index in range(line, line + view.size):
                show(view.lines[index])
        except IndexError:
            break
        else:
            line += view.size
            if show(prompt):
                break
    show(line)
    return 5
def pages_else(view, show, prompt):
    line = 0
    while 1:
        try:
            for index in range(line, line + view.size):
                show(view.lines[index])
        except IndexError:
            break
        else:
            line += view.size
            if show(prompt):
                break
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
        if show(line):
            return None
    return None
def source_pass_after_try(view, show):
    try:
        show(view)
    except IndexError:
        return 1
    else:
        pass
        show(2)
        return 3
def continuation_comprehension(items, first, second):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.10, first line 114; 60 code bytes
    # 000000  SETUP_FINALLY 6 (to 14)
    # 000002  LOAD_FAST 1 (first)
    # 000004  LOAD_CONST 1 (0)
    # 000006  CALL_FUNCTION 1
    # 000008  POP_TOP
    # 000010  POP_BLOCK
    # 000012  JUMP_FORWARD 14 (to 42)
    # 000014  DUP_TOP
    # 000016  LOAD_GLOBAL 0 (ValueError)
    # 000018  JUMP_IF_NOT_EXC_MATCH 20 (to 40)
    # 000020  POP_TOP
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  LOAD_FAST 2 (second)
    # 000028  LOAD_CONST 2 (1)
    # 000030  CALL_FUNCTION 1
    # 000032  POP_TOP
    # 000034  POP_EXCEPT
    # 000036  LOAD_CONST 3 (9)
    # 000038  RETURN_VALUE
    # 000040  RERAISE 0
    # 000042  LOAD_CONST 4 (<marshal kind 19, count 0>)
    # 000044  LOAD_CONST 5 (continuation_comprehension.<locals>.<listcomp>)
    # 000046  MAKE_FUNCTION 0
    # 000048  LOAD_FAST 0 (items)
    # 000050  GET_ITER
    # 000052  CALL_FUNCTION 1
    # 000054  STORE_FAST 3 (kept)
    # 000056  LOAD_CONST 3 (9)
    # 000058  RETURN_VALUE
    # detached implicit child; outer iterable is unknown; () is an opaque placeholder
    [item for item in () if item]
