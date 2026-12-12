# INCOMPLETE Python module; marked fallback bodies are not recovered source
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
    return None
def finally_arm(ok, cleanup):
    try:
        if ok:
            pass
        else:
            raise
    finally:
        cleanup()
    return None
def close_after(reader, stream):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 38; 48 code bytes
    # 000000  SETUP_FINALLY 28 (to 30) | 000002  LOAD_FAST 0 (reader) | 000004  LOAD_FAST 1 (stream) | 000006  CALL_FUNCTION 1 | 000008  POP_TOP | 000010  LOAD_FAST 1 (stream) | 000012  POP_BLOCK | 000014  LOAD_FAST 1 (stream) | 000016  POP_JUMP_IF_FALSE 26 (to 26) | 000018  LOAD_FAST 1 (stream) | 000020  LOAD_METHOD 0 (close) | 000022  CALL_METHOD 0 | 000024  POP_TOP | 000026  RETURN_VALUE | 000028  JUMP_FORWARD 14 (to 44) | 000030  LOAD_FAST 1 (stream) | 000032  POP_JUMP_IF_FALSE 42 (to 42) | 000034  LOAD_FAST 1 (stream) | 000036  LOAD_METHOD 0 (close) | 000038  CALL_METHOD 0 | 000040  POP_TOP | 000042  RERAISE | 000044  LOAD_CONST 0 (None) | 000046  RETURN_VALUE | 
def handler_value(load, flag):
    try:
        load()
    except LookupError as exc:
        if exc.args:
            flag = 1
        else:
            raise
    return flag
