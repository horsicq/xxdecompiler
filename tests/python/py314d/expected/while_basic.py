def advance(value):
    while value:
        value = step(value)
    return value
def bounded(value, limit):
    while value < limit:
        value += 1
    return value
