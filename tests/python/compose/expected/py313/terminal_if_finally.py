def visit(value):
    try:
        if value:
            raise RuntimeError(value)
    except ValueError:
        pass
    else:
        commit()
    finally:
        cleanup()
    return value
