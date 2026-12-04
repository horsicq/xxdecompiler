def f(x):
    try:
        x()
    except ValueError:
        x.fix()
    finally:
        x.close()
    return None
