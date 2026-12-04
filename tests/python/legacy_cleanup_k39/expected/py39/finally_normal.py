def f(x):
    try:
        x()
    finally:
        x.close()
    return None
