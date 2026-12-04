import invented_primary as backend
from invented_names import *
backend = alternate
del backend
try:
    import invented_optional as optional
except ImportError:
    optional = None
with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()
def imported(value):
    return backend.transform(value)
def protected(value):
    return optional.transform(value, mode=True)
class Collision:
    def backend(self):
        pass
    def global_receiver(self, value):
        return backend.transform(value)
def safe(value):
    return value + 1
