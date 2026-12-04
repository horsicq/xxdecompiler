def values(xs, x, y):
    text = f'''%s:%s''' % (x, y)
    return (text + str(v) for v in xs)
