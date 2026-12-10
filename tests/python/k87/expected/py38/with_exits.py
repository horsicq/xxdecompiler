# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K87: with statements whose suite returns a constant or raises before\x0astatements behind the with, and a with statement inside a try statement with\x0aa bare handler. Compile only.'
def first_size(stream, log):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 8; 40 code bytes
    # 000000  LOAD_FAST 0 (stream) | 000002  SETUP_WITH 16 (to 20) | 000004  POP_TOP | 000006  POP_BLOCK | 000008  BEGIN_FINALLY | 000010  WITH_CLEANUP_START | 000012  WITH_CLEANUP_FINISH | 000014  POP_FINALLY 0 | 000016  LOAD_CONST 1 (4) | 000018  RETURN_VALUE | 000020  WITH_CLEANUP_START | 000022  WITH_CLEANUP_FINISH | 000024  END_FINALLY | 000026  LOAD_FAST 1 (log) | 000028  LOAD_METHOD 0 (append) | 000030  LOAD_FAST 0 (stream) | 000032  CALL_METHOD 1 | 000034  POP_TOP | 000036  LOAD_CONST 0 (None) | 000038  RETURN_VALUE | 
def first_name(stream, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 14; 48 code bytes
    # 000000  LOAD_FAST 0 (stream) | 000002  SETUP_WITH 24 (to 28) | 000004  STORE_FAST 2 (handle) | 000006  LOAD_FAST 2 (handle) | 000008  LOAD_METHOD 0 (check) | 000010  CALL_METHOD 0 | 000012  POP_TOP | 000014  POP_BLOCK | 000016  BEGIN_FINALLY | 000018  WITH_CLEANUP_START | 000020  WITH_CLEANUP_FINISH | 000022  POP_FINALLY 0 | 000024  LOAD_CONST 1 (name) | 000026  RETURN_VALUE | 000028  WITH_CLEANUP_START | 000030  WITH_CLEANUP_FINISH | 000032  END_FINALLY | 000034  LOAD_FAST 1 (log) | 000036  LOAD_METHOD 1 (append) | 000038  LOAD_FAST 0 (stream) | 000040  CALL_METHOD 1 | 000042  POP_TOP | 000044  LOAD_CONST 0 (None) | 000046  RETURN_VALUE | 
def refuse(stream, log):
    with stream:
        raise ValueError(stream)
    log.append(stream)
def refuse_named(stream, log):
    with stream as handle:
        handle.check()
        raise ValueError(handle)
    log.append(stream)
    return log
def guarded(stream, log):
    try:
        with stream:
            log.append(stream)
    except:
        log.append(None)
    log.append(log)
def guarded_named(stream, log):
    try:
        with stream as handle:
            handle.read()
            log.append(handle)
    except:
        log.append(None)
        return log
    return None
