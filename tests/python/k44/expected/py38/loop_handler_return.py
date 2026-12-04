def f(items, read, first):
    for item in items:
        try:
            read(item)
        except first:
            return item
    return None
