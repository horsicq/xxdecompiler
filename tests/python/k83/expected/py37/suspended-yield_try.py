'A generator suspends inside a try body with one handler.'
def f(rows, g):
    try:
        (yield rows)
    except KeyError:
        g()
    return None
