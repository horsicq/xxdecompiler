if enabled:
    try:
        prepare()
    except ValueError:
        pass
def visit(*, follow=False, directory=None):
    return follow, directory
probe('follow')
