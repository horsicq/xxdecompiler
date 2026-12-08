def f(fs, g, q):
    for f in fs:
        try:
            g(f)
        except KeyError as e:
            return e
        except Exception as e:
            raise ValueError(f, e)
    q()
    return None
