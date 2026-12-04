def f(items, read, first, write):
    for item in items:
        try:
            value = read(item)
        except first:
            write(None)
        else:
            write(value)
    return None
