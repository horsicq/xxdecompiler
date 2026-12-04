def visit(kind, token):
    if kind == 1:
        prepare()
        return token
    if kind == 2:
        try:
            use(token)
        finally:
            cleanup()
        return token
    if kind == 3:
        recover()
        return token
    raise ValueError(kind)
