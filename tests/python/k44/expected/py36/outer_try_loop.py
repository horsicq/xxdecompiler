def f(items, read, first):
    try:
        for item in items:
            if not item:
                continue
            read(item)
    except first:
        read()
    return None
