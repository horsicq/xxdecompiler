'Module text kept as the module docstring.'
try:
    from fast_backend import transform
except ImportError:
    transform = None
class Holder:
    __doc__ = 'Class text kept as the class docstring.'
    try:
        from fast_backend import level
    except ImportError:
        level = 0
