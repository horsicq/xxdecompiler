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
    # FALLBACK code object 4; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 42; 36 code bytes
    # 000000  SETUP_FINALLY 20 (to 22) | 000002  LOAD_FAST 0 (handle) | 000004  LOAD_METHOD 1 (flush) | 000006  LOAD_FAST 1 (name) | 000008  CALL_METHOD 1 | 000010  POP_TOP | 000012  LOAD_FAST 0 (handle) | 000014  LOAD_ATTR 2 (size) | 000016  POP_BLOCK | 000018  CALL_FINALLY 2 (to 22) | 000020  RETURN_VALUE | 000022  LOAD_GLOBAL 0 (RuntimeError) | 000024  LOAD_FAST 1 (name) | 000026  CALL_FUNCTION 1 | 000028  RAISE_VARARGS 1 | 000030  END_FINALLY | 000032  LOAD_CONST 0 (None) | 000034  RETURN_VALUE | 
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
    # FALLBACK code object 9; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 99; 64 code bytes
    # 000000  SETUP_FINALLY 48 (to 50) | 000002  SETUP_FINALLY 14 (to 18) | 000004  LOAD_FAST 0 (journal) | 000006  LOAD_METHOD 1 (write) | 000008  LOAD_FAST 1 (entry) | 000010  CALL_METHOD 1 | 000012  POP_TOP | 000014  POP_BLOCK | 000016  JUMP_FORWARD 18 (to 36) | 000018  POP_TOP | 000020  POP_TOP | 000022  POP_TOP | 000024  POP_EXCEPT | 000026  POP_BLOCK | 000028  CALL_FINALLY 20 (to 50) | 000030  LOAD_CONST 0 (None) | 000032  RETURN_VALUE | 000034  END_FINALLY | 000036  LOAD_FAST 0 (journal) | 000038  LOAD_METHOD 2 (sync) | 000040  LOAD_FAST 1 (entry) | 000042  CALL_METHOD 1 | 000044  POP_TOP | 000046  POP_BLOCK | 000048  BEGIN_FINALLY | 000050  LOAD_FAST 0 (journal) | 000052  LOAD_METHOD 0 (close) | 000054  CALL_METHOD 0 | 000056  POP_TOP | 000058  END_FINALLY | 000060  LOAD_CONST 0 (None) | 000062  RETURN_VALUE | 
def release(lock, log):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 110; 56 code bytes
    # 000000  SETUP_FINALLY 12 (to 14) | 000002  LOAD_FAST 0 (lock) | 000004  LOAD_METHOD 2 (acquire) | 000006  CALL_METHOD 0 | 000008  POP_TOP | 000010  POP_BLOCK | 000012  BEGIN_FINALLY | 000014  SETUP_FINALLY 12 (to 28) | 000016  LOAD_FAST 0 (lock) | 000018  LOAD_METHOD 0 (release) | 000020  CALL_METHOD 0 | 000022  POP_TOP | 000024  POP_BLOCK | 000026  JUMP_FORWARD 22 (to 50) | 000028  POP_TOP | 000030  POP_TOP | 000032  POP_TOP | 000034  LOAD_FAST 1 (log) | 000036  LOAD_METHOD 1 (append) | 000038  LOAD_FAST 0 (lock) | 000040  CALL_METHOD 1 | 000042  POP_TOP | 000044  POP_EXCEPT | 000046  JUMP_FORWARD 2 (to 50) | 000048  END_FINALLY | 000050  END_FINALLY | 000052  LOAD_CONST 0 (None) | 000054  RETURN_VALUE | 
def release_typed(lock, log):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 120; 84 code bytes
    # 000000  SETUP_FINALLY 22 (to 24) | 000002  LOAD_FAST 0 (lock) | 000004  LOAD_METHOD 3 (acquire) | 000006  CALL_METHOD 0 | 000008  POP_TOP | 000010  LOAD_FAST 1 (log) | 000012  LOAD_METHOD 2 (append) | 000014  LOAD_FAST 0 (lock) | 000016  CALL_METHOD 1 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  BEGIN_FINALLY | 000024  SETUP_FINALLY 12 (to 38) | 000026  LOAD_FAST 0 (lock) | 000028  LOAD_METHOD 0 (release) | 000030  CALL_METHOD 0 | 000032  POP_TOP | 000034  POP_BLOCK | 000036  JUMP_FORWARD 30 (to 68) | 000038  DUP_TOP | 000040  LOAD_GLOBAL 1 (RuntimeError) | 000042  COMPARE_OP 10 (exception match) | 000044  POP_JUMP_IF_FALSE 66 (to 66) | 000046  POP_TOP | 000048  POP_TOP | 000050  POP_TOP | 000052  LOAD_FAST 1 (log) | 000054  LOAD_METHOD 2 (append) | 000056  LOAD_FAST 0 (lock) | 000058  CALL_METHOD 1 | 000060  POP_TOP | 000062  POP_EXCEPT | 000064  JUMP_FORWARD 2 (to 68) | 000066  END_FINALLY | 000068  LOAD_FAST 1 (log) | 000070  LOAD_METHOD 2 (append) | 000072  LOAD_CONST 0 (None) | 000074  CALL_METHOD 1 | 000076  POP_TOP | 000078  END_FINALLY | 000080  LOAD_CONST 0 (None) | 000082  RETURN_VALUE | 
def release_nested(lock, log):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 132; 82 code bytes
    # 000000  SETUP_FINALLY 12 (to 14) | 000002  LOAD_FAST 0 (lock) | 000004  LOAD_METHOD 3 (acquire) | 000006  CALL_METHOD 0 | 000008  POP_TOP | 000010  POP_BLOCK | 000012  BEGIN_FINALLY | 000014  SETUP_FINALLY 12 (to 28) | 000016  LOAD_FAST 0 (lock) | 000018  LOAD_METHOD 0 (release) | 000020  CALL_METHOD 0 | 000022  POP_TOP | 000024  POP_BLOCK | 000026  JUMP_FORWARD 48 (to 76) | 000028  POP_TOP | 000030  POP_TOP | 000032  POP_TOP | 000034  SETUP_FINALLY 12 (to 48) | 000036  LOAD_FAST 0 (lock) | 000038  LOAD_METHOD 1 (reset) | 000040  CALL_METHOD 0 | 000042  POP_TOP | 000044  POP_BLOCK | 000046  JUMP_FORWARD 22 (to 70) | 000048  POP_TOP | 000050  POP_TOP | 000052  POP_TOP | 000054  LOAD_FAST 1 (log) | 000056  LOAD_METHOD 2 (append) | 000058  LOAD_FAST 0 (lock) | 000060  CALL_METHOD 1 | 000062  POP_TOP | 000064  POP_EXCEPT | 000066  JUMP_FORWARD 2 (to 70) | 000068  END_FINALLY | 000070  POP_EXCEPT | 000072  JUMP_FORWARD 2 (to 76) | 000074  END_FINALLY | 000076  END_FINALLY | 000078  LOAD_CONST 0 (None) | 000080  RETURN_VALUE | 
