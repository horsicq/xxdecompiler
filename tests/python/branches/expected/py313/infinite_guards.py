def return_guard(check):
    while True:
        item = check()
        if not item:
            return item
        check(item)
def break_guard(check):
    while True:
        item = check()
        if not item:
            pass
            return item
        check(item)
def break_effect(check):
    while True:
        item = check()
        if not item:
            check(item)
            break
        check(item)
    check(item)
    return item
def raise_guard(check):
    while True:
        item = check()
        if not item:
            raise ValueError(item)
        check(item)
def nested_guard(check):
    while True:
        item = check()
        if item:
            if not check(item):
                return item
            check(item)
