def f(rows):
    for row in rows:
        try:
            load(row)
        except KeyError:
            if skip(row):
                continue
            note(row)
        tail(row)
    return done()
