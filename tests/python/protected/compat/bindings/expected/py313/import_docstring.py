import invented_backend as backend
with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()
def imported(value):
    'A compiler-folded anchor reuses this existing docstring constant.'
    return backend.transform(value)
def safe(value):
    return value + 1
