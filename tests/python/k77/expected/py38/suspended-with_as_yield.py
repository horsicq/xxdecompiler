'A generator suspends inside a with body that binds its manager.'
def f(path, opened):
    with opened(path) as handle:
        (yield handle.read())
    (yield path)
