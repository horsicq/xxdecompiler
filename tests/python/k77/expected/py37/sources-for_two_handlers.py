'Two handlers lead back to the loop header; one of them does work first.'
def f(names, load, log):
    for name in names:
        try:
            return load(name)
        except OSError:
            log(name)
        except ValueError:
            pass
    return None
