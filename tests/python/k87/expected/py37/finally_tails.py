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
    # CPython 3.7, first line 72; 100 code bytes
    # 000000  SETUP_FINALLY 84 (to 86) | 000002  SETUP_EXCEPT 14 (to 18) | 000004  LOAD_FAST 0 (journal) | 000006  LOAD_METHOD 0 (write) | 000008  LOAD_FAST 1 (entry) | 000010  CALL_METHOD 1 | 000012  POP_TOP | 000014  POP_BLOCK | 000016  JUMP_FORWARD 44 (to 62) | 000018  DUP_TOP | 000020  LOAD_GLOBAL 1 (OSError) | 000022  COMPARE_OP 10 (exception match) | 000024  POP_JUMP_IF_FALSE 60 (to 60) | 000026  POP_TOP | 000028  STORE_FAST 3 (error) | 000030  POP_TOP | 000032  SETUP_FINALLY 14 (to 48) | 000034  LOAD_FAST 2 (log) | 000036  LOAD_METHOD 2 (append) | 000038  LOAD_FAST 3 (error) | 000040  CALL_METHOD 1 | 000042  POP_TOP | 000044  POP_BLOCK | 000046  LOAD_CONST 0 (None) | 000048  LOAD_CONST 0 (None) | 000050  STORE_FAST 3 (error) | 000052  DELETE_FAST 3 (error) | 000054  END_FINALLY | 000056  POP_EXCEPT | 000058  JUMP_FORWARD 22 (to 82) | 000060  END_FINALLY | 000062  LOAD_FAST 0 (journal) | 000064  LOAD_METHOD 3 (sync) | 000066  LOAD_FAST 1 (entry) | 000068  CALL_METHOD 1 | 000070  POP_TOP | 000072  LOAD_FAST 2 (log) | 000074  LOAD_METHOD 2 (append) | 000076  LOAD_FAST 1 (entry) | 000078  CALL_METHOD 1 | 000080  POP_TOP | 000082  POP_BLOCK | 000084  LOAD_CONST 0 (None) | 000086  LOAD_FAST 0 (journal) | 000088  LOAD_METHOD 4 (close) | 000090  CALL_METHOD 0 | 000092  POP_TOP | 000094  END_FINALLY | 000096  LOAD_CONST 0 (None) | 000098  RETURN_VALUE | 
def commit_all(journal, entries, log):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # legacy bare-handler loop boundary is not proven
    ...
    # CPython 3.7, first line 85; 84 code bytes
    # 000000  SETUP_LOOP 78 (to 80) | 000002  LOAD_FAST 1 (entries) | 000004  GET_ITER | 000006  FOR_ITER 70 (to 78) | 000008  STORE_FAST 3 (entry) | 000010  SETUP_FINALLY 54 (to 66) | 000012  SETUP_EXCEPT 14 (to 28) | 000014  LOAD_FAST 0 (journal) | 000016  LOAD_METHOD 0 (write) | 000018  LOAD_FAST 3 (entry) | 000020  CALL_METHOD 1 | 000022  POP_TOP | 000024  POP_BLOCK | 000026  JUMP_FORWARD 24 (to 52) | 000028  POP_TOP | 000030  POP_TOP | 000032  POP_TOP | 000034  LOAD_FAST 2 (log) | 000036  LOAD_METHOD 1 (append) | 000038  LOAD_FAST 3 (entry) | 000040  CALL_METHOD 1 | 000042  POP_TOP | 000044  CONTINUE_LOOP 6 (to 6) | 000046  POP_EXCEPT | 000048  JUMP_FORWARD 12 (to 62) | 000050  END_FINALLY | 000052  LOAD_FAST 0 (journal) | 000054  LOAD_METHOD 2 (sync) | 000056  LOAD_FAST 3 (entry) | 000058  CALL_METHOD 1 | 000060  POP_TOP | 000062  POP_BLOCK | 000064  LOAD_CONST 0 (None) | 000066  LOAD_FAST 0 (journal) | 000068  LOAD_METHOD 3 (close) | 000070  CALL_METHOD 0 | 000072  POP_TOP | 000074  END_FINALLY | 000076  JUMP_ABSOLUTE 6 (to 6) | 000078  POP_BLOCK | 000080  LOAD_FAST 2 (log) | 000082  RETURN_VALUE | 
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
