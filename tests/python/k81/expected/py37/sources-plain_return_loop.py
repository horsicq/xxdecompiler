def f(fs, g):
    for x in fs:
        try:
            g(x)
        except KeyError as e:
            g(e)
        except Exception:
            return 5
    return None
