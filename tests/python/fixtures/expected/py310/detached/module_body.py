try:
    import _missing_optional_backend
except ImportError:
    pass
else:
    _missing_optional_backend = None
def alpha(x):
    return x + 1
def beta(x, y=3):
    return x * y
class Gamma:
    def method(self, v):
        return v - 1
