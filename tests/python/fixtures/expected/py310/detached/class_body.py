class Handler:
    try:
        import _missing_optional_backend
    except ImportError:
        pass
    else:
        pass
    def good(self, x):
        return x * 2
    def other(self):
        return 7
