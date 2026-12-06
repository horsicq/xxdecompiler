def f(rows, lock):
    for row in rows:
        with lock as held:
            if skip(row):
                continue
            load(held)
    return done()
