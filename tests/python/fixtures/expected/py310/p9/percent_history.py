def values(xs, x, y):
    text = '%s:%s' % (x, y)
    return (text + str(v) for v in xs)
