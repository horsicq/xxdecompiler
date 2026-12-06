def f(rows):
    for row in rows:
        try:
            try:
                if skip(row):
                    continue
                load(row)
            except KeyError:
                if last(row):
                    break
                note(row)
        except ValueError:
            other(row)
    return done()
