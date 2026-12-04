def conjunction(left, right):
    while left and right:
        left = step(left)
    return right
def calls(probe, value, limit):
    while probe(value) and value < limit:
        value += 1
    return value
def linked(value):
    while value is not None:
        value = step(value)
    return value
