def choose(outer, inner):
    try:
        action()
    finally:
        if outer:
            if inner:
                first()
            second()
    following()
