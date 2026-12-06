def f(rows, lock):
    for row in rows:
        with lock:
            if last(row):
                break
            load(row)
    return done()
