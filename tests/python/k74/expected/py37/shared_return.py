def f(rows, lock):
    with lock: pass
    while rows:
        try:
            if skip(rows):
                continue
            return load(rows)
        except KeyError:
            break
    return None
