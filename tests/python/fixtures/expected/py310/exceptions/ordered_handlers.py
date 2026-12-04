def run(f):
    try:
        f()
    except ValueError:
        first()
    except TypeError:
        second()
    return None
