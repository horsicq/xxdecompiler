def f(rows):
    while rows:
        try:
            if skip(rows):
                continue
            return load(rows)
        except KeyError:
            break
    return None
