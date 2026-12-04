def visit():
    if mode == 1:
        try:
            prepare()
        except ValueError:
            pass
        commit()
    elif mode == 2:
        try:
            recover()
        except ImportError:
            pass
        commit()
    else:
        raise RuntimeError('mode')
    after()
    return marker
