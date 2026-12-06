def f(rows):
    for row in rows:
        try:
            if last(row):
                break
            load(row)
        finally:
            close(row)
    return done()
