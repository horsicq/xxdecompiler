def f(value, q):
    try:
        value()
    except StopIteration as exc:
        return exc
    except RuntimeError as exc:
        q(exc)
    q(1)
    return None
