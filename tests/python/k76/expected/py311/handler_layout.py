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
        else:
            effect(item)
def drain_then_leave(queue, effect):
    while 1:
        try:
            item = queue.get()
        except LookupError:
            break
        effect(item)
    return 3
def pages(view, show, prompt):
    line = 0
    while 1:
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
def source_pass_after_try(view, show):
    try:
        show(view)
    except IndexError:
        return 1
    pass
    show(2)
    return 3
def continuation_comprehension(items, first, second):
    try:
        first(0)
    except ValueError:
        second(1)
        return 9
    kept = [item for item in items if item]
    return 9
