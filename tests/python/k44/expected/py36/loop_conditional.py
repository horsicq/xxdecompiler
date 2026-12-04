def f(items, read, first, flag):
    for item in items:
        try:
            value = read(item)
            if flag:
                read(value)
        except first:
            pass
    return None
