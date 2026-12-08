def f(fs, g, q):
    while fs:
        try:
            g(fs)
        except KeyError as e:
            return e
        except Exception:
            q(1)
    return None
