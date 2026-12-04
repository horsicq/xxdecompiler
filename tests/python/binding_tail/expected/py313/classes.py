import invented_backend as backend
with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()
class Documented:
    __doc__ = 'The existing class qualification constant precedes its user docstring.'
    value = backend.transform('documented')
class Undocumented:
    value = backend.transform('undocumented')
class Keywords:
    value = backend.transform('keywords', option=True)
def safe(value):
    return value + 1
