def identity(values, target):
    for value in values:
        if value is target:
            accept(value)
    return None
def membership(values, allowed):
    for value in values:
        if value in allowed:
            accept(value)
    return None
