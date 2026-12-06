def f(rows):
    for row in rows:
        try:
            if last(row):
                break
            load(row)
        except KeyError:
            note(row)
    return done()
