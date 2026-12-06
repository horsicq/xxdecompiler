def f(rows):
    for row in rows:
        try:
            load(row)
        except KeyError:
            break
        tail(row)
    return done()
