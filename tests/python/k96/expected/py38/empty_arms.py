def keep_missing(load):
    try:
        load()
    except ImportError as exc:
        if exc.name == 'optional':
            pass
        else:
            raise
    return None
def keep_any(load, quiet):
    try:
        load()
    except LookupError:
        if quiet:
            pass
        else:
            raise
    return None
def guarded(lock, ok):
    with lock:
        if ok:
            pass
        else:
            raise
def finally_arm(ok, cleanup):
    try:
        if ok:
            pass
        else:
            raise
    finally:
        cleanup()
def close_after(reader, stream):
    try:
        reader(stream)
        return stream
    finally:
        if stream:
            stream.close()
def handler_value(load, flag):
    try:
        load()
    except LookupError as exc:
        if exc.args:
            flag = 1
        else:
            raise
    return flag
