def f(fs, g):
    for f in fs:
        try:
            g(f)
        except Exception as e:
            raise ValueError(f, e)
    return None
