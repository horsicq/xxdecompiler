def caller(f, args, kw):
    return f(1, *args, fixed=2, **kw)
