try:
    import _missing_optional_backend
except ImportError:
    pass
else:
    pass
def outer(a):
    def inner(b):
        return b + a
    return inner
