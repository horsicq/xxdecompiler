'A for loop delegates inside try and handles the failure.'
def f(rows, g):
    for row in rows:
        try:
            (yield from row)
        except (TypeError, ValueError):
            g(None)
            continue
        g(row)
    return None
