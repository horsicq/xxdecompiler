def f(value, q):
    try:
        value()
    except StopIteration as exc:
        raise KeyError(exc)
    except RuntimeError as exc:
        q(exc)
    except OSError:
        q(2)
    q(1)
    return None
