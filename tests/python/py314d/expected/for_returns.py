def first(items, value):
    for item in items:
        if item is value or item == value:
            return item
    return None
def single(items, value):
    for item in items:
        if item is value:
            return True
    return False
