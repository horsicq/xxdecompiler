def f(x):
    try:
        try:
            x()
        finally:
            x.flush()
    finally:
        x.close()
    return None
