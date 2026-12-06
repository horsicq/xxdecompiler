'Controls for the single-fact edits closed after the K76 review.\x0a\x0aCompile-only fixture: nothing here is executed by the tests.\x0a'
def parse_items(text, end, scan, skip, fail):
    values = []
    nextchar = text[end:end + 1]
    if nextchar == ']':
        return values, end + 1
    while True:
        try:
            value, end = scan(text, end)
        except StopIteration as err:
            raise fail('value', text, err.value) from None
        values.append(value)
        nextchar = text[end:end + 1]
        end += 1
        if nextchar == ']':
            pass
            return values, end
        if nextchar != ',':
            raise fail('delimiter', text, end - 1)
        skip(text, end)
def reap(pending, data):
    pop = pending.pop
    while True:
        try:
            key = pop()
        except IndexError:
            return None
        try:
            del data[key]
        except KeyError:
            pass
def loop_after_try(first, second, third, test):
    first()
    try:
        second()
    except ValueError:
        pass
    while True:
        if test():
            continue
        third()
def loop_in_handler(first, second, third, test, stop):
    first()
    try:
        second()
    except ValueError:
        while True:
            if test():
                continue
            if stop():
                return 1
            third()
    else:
        return None
def nested_forever(flag, test, effect, after):
    while True:
        if flag():
            while True:
                if test():
                    continue
                effect()
        after()
def else_leaves(source, effect):
    try:
        value = effect(source)
    except ValueError:
        raise KeyError from None
    effect(value)
    if value == 1:
        return value
    if value != 2:
        raise KeyError
    return 3
def branch_then_pass(flag, show):
    try:
        if flag:
            show(flag)
        else:
            show(0)
    except ValueError:
        return 1
    else:
        show(2)
        return None
