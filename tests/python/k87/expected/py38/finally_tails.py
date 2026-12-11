# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K87: suites that end a finally statement or a handler: nested handler\x0aepilogues, a finally suite that cannot reach its end and an else suite inside\x0aa finally statement. Compile only.'
def reload_cache(store, key):
    try:
        store.load(key)
    except:
        store.reset(key)
        try:
            store.rebuild(key)
        except:
            store.drop(key)
    return None
def reload_and_log(store, key, log):
    try:
        store.load(key)
    except:
        store.reset(key)
        try:
            store.rebuild(key)
        except:
            store.drop(key)
    log.append(key)
    return None
def reload_typed(store, key):
    try:
        store.load(key)
    except KeyError:
        store.reset(key)
        try:
            store.rebuild(key)
        except ValueError:
            store.drop(key)
    return None
def close_strict(handle, name):
    try:
        handle.flush(name)
        return handle.size
    finally:
        raise RuntimeError(name)
def close_checked(handle, name, items):
    try:
        for item in items:
            handle.write(item)
    finally:
        if handle.broken:
            raise RuntimeError(name)
        raise ValueError(name)
def commit(journal, entry, log):
    try:
        journal.write(entry)
    except:
        log.append(entry)
    else:
        journal.sync(entry)
    finally:
        journal.close()
    log.append(journal)
def commit_typed(journal, entry, log):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # legacy else/finally continuation requires additional exit provenance
    ...
    # CPython 3.8, first line 72; 100 code bytes
    # 000000  SETUP_FINALLY 84 (to 86) | 000002  SETUP_FINALLY 14 (to 18) | 000004  LOAD_FAST 0 (journal) | 000006  LOAD_METHOD 1 (write) | 000008  LOAD_FAST 1 (entry) | 000010  CALL_METHOD 1 | 000012  POP_TOP | 000014  POP_BLOCK | 000016  JUMP_FORWARD 44 (to 62) | 000018  DUP_TOP | 000020  LOAD_GLOBAL 2 (OSError) | 000022  COMPARE_OP 10 (exception match) | 000024  POP_JUMP_IF_FALSE 60 (to 60) | 000026  POP_TOP | 000028  STORE_FAST 3 (error) | 000030  POP_TOP | 000032  SETUP_FINALLY 14 (to 48) | 000034  LOAD_FAST 2 (log) | 000036  LOAD_METHOD 3 (append) | 000038  LOAD_FAST 3 (error) | 000040  CALL_METHOD 1 | 000042  POP_TOP | 000044  POP_BLOCK | 000046  BEGIN_FINALLY | 000048  LOAD_CONST 0 (None) | 000050  STORE_FAST 3 (error) | 000052  DELETE_FAST 3 (error) | 000054  END_FINALLY | 000056  POP_EXCEPT | 000058  JUMP_FORWARD 22 (to 82) | 000060  END_FINALLY | 000062  LOAD_FAST 0 (journal) | 000064  LOAD_METHOD 4 (sync) | 000066  LOAD_FAST 1 (entry) | 000068  CALL_METHOD 1 | 000070  POP_TOP | 000072  LOAD_FAST 2 (log) | 000074  LOAD_METHOD 3 (append) | 000076  LOAD_FAST 1 (entry) | 000078  CALL_METHOD 1 | 000080  POP_TOP | 000082  POP_BLOCK | 000084  BEGIN_FINALLY | 000086  LOAD_FAST 0 (journal) | 000088  LOAD_METHOD 0 (close) | 000090  CALL_METHOD 0 | 000092  POP_TOP | 000094  END_FINALLY | 000096  LOAD_CONST 0 (None) | 000098  RETURN_VALUE | 
def commit_all(journal, entries, log):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 85; 86 code bytes
    # 000000  LOAD_FAST 1 (entries) | 000002  GET_ITER | 000004  FOR_ITER 76 (to 82) | 000006  STORE_FAST 3 (entry) | 000008  SETUP_FINALLY 60 (to 70) | 000010  SETUP_FINALLY 14 (to 26) | 000012  LOAD_FAST 0 (journal) | 000014  LOAD_METHOD 1 (write) | 000016  LOAD_FAST 3 (entry) | 000018  CALL_METHOD 1 | 000020  POP_TOP | 000022  POP_BLOCK | 000024  JUMP_FORWARD 30 (to 56) | 000026  POP_TOP | 000028  POP_TOP | 000030  POP_TOP | 000032  LOAD_FAST 2 (log) | 000034  LOAD_METHOD 2 (append) | 000036  LOAD_FAST 3 (entry) | 000038  CALL_METHOD 1 | 000040  POP_TOP | 000042  POP_EXCEPT | 000044  POP_BLOCK | 000046  CALL_FINALLY 22 (to 70) | 000048  JUMP_ABSOLUTE 4 (to 4) | 000050  POP_EXCEPT | 000052  JUMP_FORWARD 12 (to 66) | 000054  END_FINALLY | 000056  LOAD_FAST 0 (journal) | 000058  LOAD_METHOD 3 (sync) | 000060  LOAD_FAST 3 (entry) | 000062  CALL_METHOD 1 | 000064  POP_TOP | 000066  POP_BLOCK | 000068  BEGIN_FINALLY | 000070  LOAD_FAST 0 (journal) | 000072  LOAD_METHOD 0 (close) | 000074  CALL_METHOD 0 | 000076  POP_TOP | 000078  END_FINALLY | 000080  JUMP_ABSOLUTE 4 (to 4) | 000082  LOAD_FAST 2 (log) | 000084  RETURN_VALUE | 
def commit_last(journal, entry):
    try:
        try:
            journal.write(entry)
        except:
            return None
        journal.sync(entry)
    finally:
        journal.close()
def release(lock, log):
    try:
        lock.acquire()
    finally:
        try:
            lock.release()
        except:
            log.append(lock)
def release_typed(lock, log):
    try:
        lock.acquire()
        log.append(lock)
    finally:
        try:
            lock.release()
        except RuntimeError:
            log.append(lock)
        log.append(None)
def release_nested(lock, log):
    try:
        lock.acquire()
    finally:
        try:
            lock.release()
        except:
            try:
                lock.reset()
            except:
                log.append(lock)
