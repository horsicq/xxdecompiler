def values(xs, ys):
    return (x + y for x in xs if x for y in ys if y)
