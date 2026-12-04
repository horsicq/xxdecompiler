def nested(items, consume):
    for outer in items:
        for inner in items:
            consume(outer, inner)
    return None
def exhaustion(items, consume):
    for item in items:
        consume(item)
    else:
        consume(None)
    return None
def conditional(condition, step, done):
    while condition():
        step()
    else:
        done()
    return None
def breaks(items, stop, consume):
    for item in items:
        if stop(item):
            break
        consume(item)
    else:
        consume(None)
    return None
def continues(items, consume):
    for item in items:
        if item:
            continue
        else:
            consume(item)
    return None
def returning(items, consume):
    for item in items:
        if item:
            return item
        consume(item)
    return None
