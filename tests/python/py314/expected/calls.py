def calls(fn, args, keywords):
    fn(1, key=2)
    fn(*args)
    return fn(*args, **keywords)
