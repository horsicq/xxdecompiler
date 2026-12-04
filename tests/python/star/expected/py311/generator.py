def f(x):
    try:
        (yield x)
    except* ValueError as e:
        handle(e)
    (yield x)
    return None
