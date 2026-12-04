def f(items, read, first, a, b):
    for item in items:
        try:
            read(item)
        except first:
            read()
        if a:
            if b:
                read(item)
    return None
