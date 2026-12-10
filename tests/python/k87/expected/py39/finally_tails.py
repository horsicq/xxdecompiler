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
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 42; 42 code bytes
    # 000000  SETUP_FINALLY 26 (to 28) | 000002  LOAD_FAST 0 (handle) | 000004  LOAD_METHOD 0 (flush) | 000006  LOAD_FAST 1 (name) | 000008  CALL_METHOD 1 | 000010  POP_TOP | 000012  LOAD_FAST 0 (handle) | 000014  LOAD_ATTR 1 (size) | 000016  POP_BLOCK | 000018  LOAD_GLOBAL 2 (RuntimeError) | 000020  LOAD_FAST 1 (name) | 000022  CALL_FUNCTION 1 | 000024  RAISE_VARARGS 1 | 000026  RETURN_VALUE | 000028  LOAD_GLOBAL 2 (RuntimeError) | 000030  LOAD_FAST 1 (name) | 000032  CALL_FUNCTION 1 | 000034  RAISE_VARARGS 1 | 000036  RERAISE | 000038  LOAD_CONST 0 (None) | 000040  RETURN_VALUE | 
def close_checked(handle, name, items):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 50; 76 code bytes
    # 000000  SETUP_FINALLY 46 (to 48) | 000002  LOAD_FAST 2 (items) | 000004  GET_ITER | 000006  FOR_ITER 14 (to 22) | 000008  STORE_FAST 3 (item) | 000010  LOAD_FAST 0 (handle) | 000012  LOAD_METHOD 0 (write) | 000014  LOAD_FAST 3 (item) | 000016  CALL_METHOD 1 | 000018  POP_TOP | 000020  JUMP_ABSOLUTE 6 (to 6) | 000022  POP_BLOCK | 000024  LOAD_FAST 0 (handle) | 000026  LOAD_ATTR 1 (broken) | 000028  POP_JUMP_IF_FALSE 38 (to 38) | 000030  LOAD_GLOBAL 2 (RuntimeError) | 000032  LOAD_FAST 1 (name) | 000034  CALL_FUNCTION 1 | 000036  RAISE_VARARGS 1 | 000038  LOAD_GLOBAL 3 (ValueError) | 000040  LOAD_FAST 1 (name) | 000042  CALL_FUNCTION 1 | 000044  RAISE_VARARGS 1 | 000046  JUMP_FORWARD 24 (to 72) | 000048  LOAD_FAST 0 (handle) | 000050  LOAD_ATTR 1 (broken) | 000052  POP_JUMP_IF_FALSE 62 (to 62) | 000054  LOAD_GLOBAL 2 (RuntimeError) | 000056  LOAD_FAST 1 (name) | 000058  CALL_FUNCTION 1 | 000060  RAISE_VARARGS 1 | 000062  LOAD_GLOBAL 3 (ValueError) | 000064  LOAD_FAST 1 (name) | 000066  CALL_FUNCTION 1 | 000068  RAISE_VARARGS 1 | 000070  RERAISE | 000072  LOAD_CONST 0 (None) | 000074  RETURN_VALUE | 
def commit(journal, entry, log):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # bare handler crosses an unproven pending cleanup state
    ...
    # CPython 3.9, first line 60; 86 code bytes
    # 000000  SETUP_FINALLY 60 (to 62) | 000002  SETUP_FINALLY 14 (to 18) | 000004  LOAD_FAST 0 (journal) | 000006  LOAD_METHOD 0 (write) | 000008  LOAD_FAST 1 (entry) | 000010  CALL_METHOD 1 | 000012  POP_TOP | 000014  POP_BLOCK | 000016  JUMP_FORWARD 22 (to 40) | 000018  POP_TOP | 000020  POP_TOP | 000022  POP_TOP | 000024  LOAD_FAST 2 (log) | 000026  LOAD_METHOD 1 (append) | 000028  LOAD_FAST 1 (entry) | 000030  CALL_METHOD 1 | 000032  POP_TOP | 000034  POP_EXCEPT | 000036  JUMP_FORWARD 12 (to 50) | 000038  RERAISE | 000040  LOAD_FAST 0 (journal) | 000042  LOAD_METHOD 2 (sync) | 000044  LOAD_FAST 1 (entry) | 000046  CALL_METHOD 1 | 000048  POP_TOP | 000050  POP_BLOCK | 000052  LOAD_FAST 0 (journal) | 000054  LOAD_METHOD 3 (close) | 000056  CALL_METHOD 0 | 000058  POP_TOP | 000060  JUMP_FORWARD 10 (to 72) | 000062  LOAD_FAST 0 (journal) | 000064  LOAD_METHOD 3 (close) | 000066  CALL_METHOD 0 | 000068  POP_TOP | 000070  RERAISE | 000072  LOAD_FAST 2 (log) | 000074  LOAD_METHOD 1 (append) | 000076  LOAD_FAST 0 (journal) | 000078  CALL_METHOD 1 | 000080  POP_TOP | 000082  LOAD_CONST 0 (None) | 000084  RETURN_VALUE | 
def commit_typed(journal, entry, log):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.9, first line 72; 110 code bytes
    # 000000  SETUP_FINALLY 94 (to 96) | 000002  SETUP_FINALLY 14 (to 18) | 000004  LOAD_FAST 0 (journal) | 000006  LOAD_METHOD 0 (write) | 000008  LOAD_FAST 1 (entry) | 000010  CALL_METHOD 1 | 000012  POP_TOP | 000014  POP_BLOCK | 000016  JUMP_FORWARD 46 (to 64) | 000018  DUP_TOP | 000020  LOAD_GLOBAL 1 (OSError) | 000022  JUMP_IF_NOT_EXC_MATCH 62 (to 62) | 000024  POP_TOP | 000026  STORE_FAST 3 (error) | 000028  POP_TOP | 000030  SETUP_FINALLY 22 (to 54) | 000032  LOAD_FAST 2 (log) | 000034  LOAD_METHOD 2 (append) | 000036  LOAD_FAST 3 (error) | 000038  CALL_METHOD 1 | 000040  POP_TOP | 000042  POP_BLOCK | 000044  POP_EXCEPT | 000046  LOAD_CONST 0 (None) | 000048  STORE_FAST 3 (error) | 000050  DELETE_FAST 3 (error) | 000052  JUMP_FORWARD 30 (to 84) | 000054  LOAD_CONST 0 (None) | 000056  STORE_FAST 3 (error) | 000058  DELETE_FAST 3 (error) | 000060  RERAISE | 000062  RERAISE | 000064  LOAD_FAST 0 (journal) | 000066  LOAD_METHOD 3 (sync) | 000068  LOAD_FAST 1 (entry) | 000070  CALL_METHOD 1 | 000072  POP_TOP | 000074  LOAD_FAST 2 (log) | 000076  LOAD_METHOD 2 (append) | 000078  LOAD_FAST 1 (entry) | 000080  CALL_METHOD 1 | 000082  POP_TOP | 000084  POP_BLOCK | 000086  LOAD_FAST 0 (journal) | 000088  LOAD_METHOD 4 (close) | 000090  CALL_METHOD 0 | 000092  POP_TOP | 000094  JUMP_FORWARD 10 (to 106) | 000096  LOAD_FAST 0 (journal) | 000098  LOAD_METHOD 4 (close) | 000100  CALL_METHOD 0 | 000102  POP_TOP | 000104  RERAISE | 000106  LOAD_CONST 0 (None) | 000108  RETURN_VALUE | 
def commit_all(journal, entries, log):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # bare handler crosses an unproven pending cleanup state
    ...
    # CPython 3.9, first line 85; 100 code bytes
    # 000000  LOAD_FAST 1 (entries) | 000002  GET_ITER | 000004  FOR_ITER 90 (to 96) | 000006  STORE_FAST 3 (entry) | 000008  SETUP_FINALLY 74 (to 84) | 000010  SETUP_FINALLY 14 (to 26) | 000012  LOAD_FAST 0 (journal) | 000014  LOAD_METHOD 0 (write) | 000016  LOAD_FAST 3 (entry) | 000018  CALL_METHOD 1 | 000020  POP_TOP | 000022  POP_BLOCK | 000024  JUMP_FORWARD 36 (to 62) | 000026  POP_TOP | 000028  POP_TOP | 000030  POP_TOP | 000032  LOAD_FAST 2 (log) | 000034  LOAD_METHOD 1 (append) | 000036  LOAD_FAST 3 (entry) | 000038  CALL_METHOD 1 | 000040  POP_TOP | 000042  POP_EXCEPT | 000044  POP_BLOCK | 000046  LOAD_FAST 0 (journal) | 000048  LOAD_METHOD 2 (close) | 000050  CALL_METHOD 0 | 000052  POP_TOP | 000054  JUMP_ABSOLUTE 4 (to 4) | 000056  POP_EXCEPT | 000058  JUMP_FORWARD 12 (to 72) | 000060  RERAISE | 000062  LOAD_FAST 0 (journal) | 000064  LOAD_METHOD 3 (sync) | 000066  LOAD_FAST 3 (entry) | 000068  CALL_METHOD 1 | 000070  POP_TOP | 000072  POP_BLOCK | 000074  LOAD_FAST 0 (journal) | 000076  LOAD_METHOD 2 (close) | 000078  CALL_METHOD 0 | 000080  POP_TOP | 000082  JUMP_ABSOLUTE 4 (to 4) | 000084  LOAD_FAST 0 (journal) | 000086  LOAD_METHOD 2 (close) | 000088  CALL_METHOD 0 | 000090  POP_TOP | 000092  RERAISE | 000094  JUMP_ABSOLUTE 4 (to 4) | 000096  LOAD_FAST 2 (log) | 000098  RETURN_VALUE | 
def commit_last(journal, entry):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # bare handler crosses an unproven pending cleanup state
    ...
    # CPython 3.9, first line 99; 78 code bytes
    # 000000  SETUP_FINALLY 62 (to 64) | 000002  SETUP_FINALLY 14 (to 18) | 000004  LOAD_FAST 0 (journal) | 000006  LOAD_METHOD 0 (write) | 000008  LOAD_FAST 1 (entry) | 000010  CALL_METHOD 1 | 000012  POP_TOP | 000014  POP_BLOCK | 000016  JUMP_FORWARD 24 (to 42) | 000018  POP_TOP | 000020  POP_TOP | 000022  POP_TOP | 000024  POP_EXCEPT | 000026  POP_BLOCK | 000028  LOAD_FAST 0 (journal) | 000030  LOAD_METHOD 1 (close) | 000032  CALL_METHOD 0 | 000034  POP_TOP | 000036  LOAD_CONST 0 (None) | 000038  RETURN_VALUE | 000040  RERAISE | 000042  LOAD_FAST 0 (journal) | 000044  LOAD_METHOD 2 (sync) | 000046  LOAD_FAST 1 (entry) | 000048  CALL_METHOD 1 | 000050  POP_TOP | 000052  POP_BLOCK | 000054  LOAD_FAST 0 (journal) | 000056  LOAD_METHOD 1 (close) | 000058  CALL_METHOD 0 | 000060  POP_TOP | 000062  JUMP_FORWARD 10 (to 74) | 000064  LOAD_FAST 0 (journal) | 000066  LOAD_METHOD 1 (close) | 000068  CALL_METHOD 0 | 000070  POP_TOP | 000072  RERAISE | 000074  LOAD_CONST 0 (None) | 000076  RETURN_VALUE | 
def release(lock, log):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 110; 92 code bytes
    # 000000  SETUP_FINALLY 48 (to 50) | 000002  LOAD_FAST 0 (lock) | 000004  LOAD_METHOD 0 (acquire) | 000006  CALL_METHOD 0 | 000008  POP_TOP | 000010  POP_BLOCK | 000012  SETUP_FINALLY 12 (to 26) | 000014  LOAD_FAST 0 (lock) | 000016  LOAD_METHOD 1 (release) | 000018  CALL_METHOD 0 | 000020  POP_TOP | 000022  POP_BLOCK | 000024  JUMP_ABSOLUTE 88 (to 88) | 000026  POP_TOP | 000028  POP_TOP | 000030  POP_TOP | 000032  LOAD_FAST 1 (log) | 000034  LOAD_METHOD 2 (append) | 000036  LOAD_FAST 0 (lock) | 000038  CALL_METHOD 1 | 000040  POP_TOP | 000042  POP_EXCEPT | 000044  JUMP_ABSOLUTE 88 (to 88) | 000046  RERAISE | 000048  JUMP_FORWARD 38 (to 88) | 000050  SETUP_FINALLY 12 (to 64) | 000052  LOAD_FAST 0 (lock) | 000054  LOAD_METHOD 1 (release) | 000056  CALL_METHOD 0 | 000058  POP_TOP | 000060  POP_BLOCK | 000062  JUMP_FORWARD 22 (to 86) | 000064  POP_TOP | 000066  POP_TOP | 000068  POP_TOP | 000070  LOAD_FAST 1 (log) | 000072  LOAD_METHOD 2 (append) | 000074  LOAD_FAST 0 (lock) | 000076  CALL_METHOD 1 | 000078  POP_TOP | 000080  POP_EXCEPT | 000082  JUMP_FORWARD 2 (to 86) | 000084  RERAISE | 000086  RERAISE | 000088  LOAD_CONST 0 (None) | 000090  RETURN_VALUE | 
def release_typed(lock, log):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 120; 134 code bytes
    # 000000  SETUP_FINALLY 74 (to 76) | 000002  LOAD_FAST 0 (lock) | 000004  LOAD_METHOD 0 (acquire) | 000006  CALL_METHOD 0 | 000008  POP_TOP | 000010  LOAD_FAST 1 (log) | 000012  LOAD_METHOD 1 (append) | 000014  LOAD_FAST 0 (lock) | 000016  CALL_METHOD 1 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  SETUP_FINALLY 12 (to 36) | 000024  LOAD_FAST 0 (lock) | 000026  LOAD_METHOD 2 (release) | 000028  CALL_METHOD 0 | 000030  POP_TOP | 000032  POP_BLOCK | 000034  JUMP_FORWARD 28 (to 64) | 000036  DUP_TOP | 000038  LOAD_GLOBAL 3 (RuntimeError) | 000040  JUMP_IF_NOT_EXC_MATCH 62 (to 62) | 000042  POP_TOP | 000044  POP_TOP | 000046  POP_TOP | 000048  LOAD_FAST 1 (log) | 000050  LOAD_METHOD 1 (append) | 000052  LOAD_FAST 0 (lock) | 000054  CALL_METHOD 1 | 000056  POP_TOP | 000058  POP_EXCEPT | 000060  JUMP_FORWARD 2 (to 64) | 000062  RERAISE | 000064  LOAD_FAST 1 (log) | 000066  LOAD_METHOD 1 (append) | 000068  LOAD_CONST 0 (None) | 000070  CALL_METHOD 1 | 000072  POP_TOP | 000074  JUMP_FORWARD 54 (to 130) | 000076  SETUP_FINALLY 12 (to 90) | 000078  LOAD_FAST 0 (lock) | 000080  LOAD_METHOD 2 (release) | 000082  CALL_METHOD 0 | 000084  POP_TOP | 000086  POP_BLOCK | 000088  JUMP_FORWARD 28 (to 118) | 000090  DUP_TOP | 000092  LOAD_GLOBAL 3 (RuntimeError) | 000094  JUMP_IF_NOT_EXC_MATCH 116 (to 116) | 000096  POP_TOP | 000098  POP_TOP | 000100  POP_TOP | 000102  LOAD_FAST 1 (log) | 000104  LOAD_METHOD 1 (append) | 000106  LOAD_FAST 0 (lock) | 000108  CALL_METHOD 1 | 000110  POP_TOP | 000112  POP_EXCEPT | 000114  JUMP_FORWARD 2 (to 118) | 000116  RERAISE | 000118  LOAD_FAST 1 (log) | 000120  LOAD_METHOD 1 (append) | 000122  LOAD_CONST 0 (None) | 000124  CALL_METHOD 1 | 000126  POP_TOP | 000128  RERAISE | 000130  LOAD_CONST 0 (None) | 000132  RETURN_VALUE | 
def release_nested(lock, log):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 132; 144 code bytes
    # 000000  SETUP_FINALLY 74 (to 76) | 000002  LOAD_FAST 0 (lock) | 000004  LOAD_METHOD 0 (acquire) | 000006  CALL_METHOD 0 | 000008  POP_TOP | 000010  POP_BLOCK | 000012  SETUP_FINALLY 12 (to 26) | 000014  LOAD_FAST 0 (lock) | 000016  LOAD_METHOD 1 (release) | 000018  CALL_METHOD 0 | 000020  POP_TOP | 000022  POP_BLOCK | 000024  JUMP_ABSOLUTE 140 (to 140) | 000026  POP_TOP | 000028  POP_TOP | 000030  POP_TOP | 000032  SETUP_FINALLY 12 (to 46) | 000034  LOAD_FAST 0 (lock) | 000036  LOAD_METHOD 2 (reset) | 000038  CALL_METHOD 0 | 000040  POP_TOP | 000042  POP_BLOCK | 000044  JUMP_FORWARD 22 (to 68) | 000046  POP_TOP | 000048  POP_TOP | 000050  POP_TOP | 000052  LOAD_FAST 1 (log) | 000054  LOAD_METHOD 3 (append) | 000056  LOAD_FAST 0 (lock) | 000058  CALL_METHOD 1 | 000060  POP_TOP | 000062  POP_EXCEPT | 000064  JUMP_FORWARD 2 (to 68) | 000066  RERAISE | 000068  POP_EXCEPT | 000070  JUMP_ABSOLUTE 140 (to 140) | 000072  RERAISE | 000074  JUMP_FORWARD 64 (to 140) | 000076  SETUP_FINALLY 12 (to 90) | 000078  LOAD_FAST 0 (lock) | 000080  LOAD_METHOD 1 (release) | 000082  CALL_METHOD 0 | 000084  POP_TOP | 000086  POP_BLOCK | 000088  JUMP_FORWARD 48 (to 138) | 000090  POP_TOP | 000092  POP_TOP | 000094  POP_TOP | 000096  SETUP_FINALLY 12 (to 110) | 000098  LOAD_FAST 0 (lock) | 000100  LOAD_METHOD 2 (reset) | 000102  CALL_METHOD 0 | 000104  POP_TOP | 000106  POP_BLOCK | 000108  JUMP_FORWARD 22 (to 132) | 000110  POP_TOP | 000112  POP_TOP | 000114  POP_TOP | 000116  LOAD_FAST 1 (log) | 000118  LOAD_METHOD 3 (append) | 000120  LOAD_FAST 0 (lock) | 000122  CALL_METHOD 1 | 000124  POP_TOP | 000126  POP_EXCEPT | 000128  JUMP_FORWARD 2 (to 132) | 000130  RERAISE | 000132  POP_EXCEPT | 000134  JUMP_FORWARD 2 (to 138) | 000136  RERAISE | 000138  RERAISE | 000140  LOAD_CONST 0 (None) | 000142  RETURN_VALUE | 
