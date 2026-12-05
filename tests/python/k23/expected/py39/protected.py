def guarded(callback):
    try:
        value = callback()
    except LookupError:
        value = 5
    return value
def multiple(callback):
    try:
        callback()
    except LookupError:
        recover()
    except ValueError:
        alternate()
    else:
        success()
    finish()
    return None
def cleanup(callback):
    try:
        callback()
    finally:
        finish()
    return None
def managed(manager, callback):
    with manager as resource:
        callback(resource)
    finish()
