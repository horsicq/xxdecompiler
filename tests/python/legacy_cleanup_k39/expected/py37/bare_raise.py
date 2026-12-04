def f(x):
    try:
        x()
    except:
        raise
    return None
