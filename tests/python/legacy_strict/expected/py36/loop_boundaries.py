def plain(items, consume):
    for item in items:
        consume(item)
    return None
def exhausted(items, consume, finish):
    for item in items:
        consume(item)
    else:
        finish()
    return None
def until(condition, consume, finish):
    while condition():
        consume()
    else:
        finish()
    return None
def nested_branch(left, right, reject):
    if left:
        if not right:
            reject()
    return None
def selected_loop(enabled, values, consume, finish):
    if enabled:
        for value in values:
            consume(value)
    else:
        finish()
    return enabled
