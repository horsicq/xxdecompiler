# INCOMPLETE Python module; marked fallback bodies are not recovered source
def keep_marked(items, marked, emit):
    for item in items:
        if marked(item):
            emit(item)
    return None
def keep_marked_continue(items, marked, emit):
    for item in items:
        if not marked(item):
            continue
        emit(item)
    return None
def keep_both(items, first, second):
    for item in items:
        if first and second:
            first(item)
            continue
    return None
def keep_nested(items, first, second):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward conditional edge
    ...
    # CPython 3.8, first line 27; 40 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 30 (to 36) | 000006  STORE_FAST 3 (item) | 000008  LOAD_FAST 1 (first) | 000010  POP_JUMP_IF_FALSE 26 (to 26) | 000012  LOAD_FAST 2 (second) | 000014  POP_JUMP_IF_FALSE 4 (to 4) | 000016  LOAD_FAST 1 (first) | 000018  LOAD_FAST 3 (item) | 000020  CALL_FUNCTION 1 | 000022  POP_TOP | 000024  JUMP_ABSOLUTE 4 (to 4) | 000026  LOAD_FAST 2 (second) | 000028  LOAD_FAST 3 (item) | 000030  CALL_FUNCTION 1 | 000032  POP_TOP | 000034  JUMP_ABSOLUTE 4 (to 4) | 000036  LOAD_CONST 0 (None) | 000038  RETURN_VALUE | 
def keep_two_continues(items, first, second):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward conditional edge
    ...
    # CPython 3.8, first line 36; 46 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 36 (to 42) | 000006  STORE_FAST 3 (item) | 000008  LOAD_FAST 3 (item) | 000010  POP_JUMP_IF_FALSE 26 (to 26) | 000012  LOAD_FAST 2 (second) | 000014  POP_JUMP_IF_FALSE 4 (to 4) | 000016  LOAD_FAST 1 (first) | 000018  LOAD_FAST 3 (item) | 000020  CALL_FUNCTION 1 | 000022  POP_TOP | 000024  JUMP_ABSOLUTE 4 (to 4) | 000026  LOAD_FAST 1 (first) | 000028  POP_JUMP_IF_FALSE 4 (to 4) | 000030  LOAD_FAST 2 (second) | 000032  LOAD_FAST 3 (item) | 000034  CALL_FUNCTION 1 | 000036  POP_TOP | 000038  JUMP_ABSOLUTE 4 (to 4) | 000040  JUMP_ABSOLUTE 4 (to 4) | 000042  LOAD_CONST 0 (None) | 000044  RETURN_VALUE | 
def defer_each(items, register):
    for item in items:
        if item:
            register(lambda : item)
            continue
    return None
def lookup_each(self, names):
    for name in names:
        found = self.find(name)
        if found:
            if not callable(getattr(self, name)):
                continue
            self.table[found.group('key')] = None
    return None
def drain(queue, handle):
    while queue:
        try:
            handle(queue)
        except LookupError:
            pass
    return None
def drain_skip(queue, handle, note):
    while queue and handle:
        if note:
            note(queue)
            continue
    return None
def drain_else(queue, handle, note):
    while queue:
        if handle:
            note(queue)
            continue
        handle(queue)
        continue
    return None
def guarded(first, second, close):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 86; 36 code bytes
    # 000000  SETUP_FINALLY 20 (to 22) | 000002  LOAD_FAST 0 (first) | 000004  POP_JUMP_IF_FALSE 18 (to 18) | 000006  LOAD_FAST 1 (second) | 000008  POP_JUMP_IF_FALSE 18 (to 18) | 000010  POP_BLOCK | 000012  CALL_FINALLY 8 (to 22) | 000014  LOAD_CONST 1 (1) | 000016  RETURN_VALUE | 000018  POP_BLOCK | 000020  BEGIN_FINALLY | 000022  LOAD_FAST 2 (close) | 000024  LOAD_FAST 0 (first) | 000026  CALL_FUNCTION 1 | 000028  POP_TOP | 000030  END_FINALLY | 000032  LOAD_CONST 0 (None) | 000034  RETURN_VALUE | 
def guarded_pass(first, second, close):
    # FALLBACK code object 13; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 94; 36 code bytes
    # 000000  SETUP_FINALLY 20 (to 22) | 000002  LOAD_FAST 0 (first) | 000004  POP_JUMP_IF_FALSE 18 (to 18) | 000006  LOAD_FAST 1 (second) | 000008  POP_JUMP_IF_FALSE 18 (to 18) | 000010  POP_BLOCK | 000012  CALL_FINALLY 8 (to 22) | 000014  LOAD_CONST 1 (1) | 000016  RETURN_VALUE | 000018  POP_BLOCK | 000020  BEGIN_FINALLY | 000022  LOAD_FAST 2 (close) | 000024  LOAD_FAST 0 (first) | 000026  CALL_FUNCTION 1 | 000028  POP_TOP | 000030  END_FINALLY | 000032  LOAD_CONST 0 (None) | 000034  RETURN_VALUE | 
def guarded_nested(first, second, close):
    # FALLBACK code object 14; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 103; 36 code bytes
    # 000000  SETUP_FINALLY 20 (to 22) | 000002  LOAD_FAST 0 (first) | 000004  POP_JUMP_IF_FALSE 18 (to 18) | 000006  LOAD_FAST 1 (second) | 000008  POP_JUMP_IF_FALSE 18 (to 18) | 000010  POP_BLOCK | 000012  CALL_FINALLY 8 (to 22) | 000014  LOAD_CONST 1 (1) | 000016  RETURN_VALUE | 000018  POP_BLOCK | 000020  BEGIN_FINALLY | 000022  LOAD_FAST 2 (close) | 000024  LOAD_FAST 0 (first) | 000026  CALL_FUNCTION 1 | 000028  POP_TOP | 000030  END_FINALLY | 000032  LOAD_CONST 0 (None) | 000034  RETURN_VALUE | 
def nested_report(task, stream):
    try:
        task.run(stream)
    except KeyError as error:
        task.report(error)
    else:
        task.done()
    finally:
        stream.close()
    return stream
def nested_quiet(load, note):
    try:
        load()
    except Exception:
        note('missing')
    finally:
        note(0)
def try_skip(items, run, note):
    # FALLBACK code object 17; creation site recovered; body unavailable
    # legacy handler latch may be a threaded else exit without explicit continue cleanup
    ...
    # CPython 3.8, first line 138; 62 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 52 (to 58) | 000006  STORE_FAST 3 (item) | 000008  LOAD_FAST 3 (item) | 000010  POP_JUMP_IF_FALSE 48 (to 48) | 000012  SETUP_FINALLY 12 (to 26) | 000014  LOAD_FAST 1 (run) | 000016  LOAD_FAST 3 (item) | 000018  CALL_FUNCTION 1 | 000020  POP_TOP | 000022  POP_BLOCK | 000024  JUMP_ABSOLUTE 4 (to 4) | 000026  DUP_TOP | 000028  LOAD_GLOBAL 0 (AttributeError) | 000030  COMPARE_OP 10 (exception match) | 000032  POP_JUMP_IF_FALSE 44 (to 44) | 000034  POP_TOP | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_EXCEPT | 000042  JUMP_ABSOLUTE 4 (to 4) | 000044  END_FINALLY | 000046  JUMP_ABSOLUTE 4 (to 4) | 000048  LOAD_FAST 2 (note) | 000050  LOAD_FAST 3 (item) | 000052  CALL_FUNCTION 1 | 000054  POP_TOP | 000056  JUMP_ABSOLUTE 4 (to 4) | 000058  LOAD_CONST 0 (None) | 000060  RETURN_VALUE | 
def try_skip_else(items, run, note):
    # FALLBACK code object 18; creation site recovered; body unavailable
    # legacy handler latch may be a threaded else exit without explicit continue cleanup
    ...
    # CPython 3.8, first line 149; 64 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 54 (to 60) | 000006  STORE_FAST 3 (item) | 000008  LOAD_FAST 3 (item) | 000010  POP_JUMP_IF_FALSE 50 (to 50) | 000012  SETUP_FINALLY 12 (to 26) | 000014  LOAD_FAST 1 (run) | 000016  LOAD_FAST 3 (item) | 000018  CALL_FUNCTION 1 | 000020  POP_TOP | 000022  POP_BLOCK | 000024  JUMP_ABSOLUTE 4 (to 4) | 000026  DUP_TOP | 000028  LOAD_GLOBAL 0 (AttributeError) | 000030  COMPARE_OP 10 (exception match) | 000032  POP_JUMP_IF_FALSE 44 (to 44) | 000034  POP_TOP | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_EXCEPT | 000042  JUMP_ABSOLUTE 4 (to 4) | 000044  END_FINALLY | 000046  JUMP_ABSOLUTE 4 (to 4) | 000048  JUMP_ABSOLUTE 4 (to 4) | 000050  LOAD_FAST 2 (note) | 000052  LOAD_FAST 3 (item) | 000054  CALL_FUNCTION 1 | 000056  POP_TOP | 000058  JUMP_ABSOLUTE 4 (to 4) | 000060  LOAD_CONST 0 (None) | 000062  RETURN_VALUE | 
def try_nested_skip(items, run, note):
    # FALLBACK code object 19; creation site recovered; body unavailable
    # legacy handler latch may be a threaded else exit without explicit continue cleanup
    ...
    # CPython 3.8, first line 161; 76 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 66 (to 72) | 000006  STORE_FAST 3 (item) | 000008  SETUP_FINALLY 38 (to 48) | 000010  SETUP_FINALLY 12 (to 24) | 000012  LOAD_FAST 1 (run) | 000014  LOAD_FAST 3 (item) | 000016  CALL_FUNCTION 1 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  JUMP_FORWARD 20 (to 44) | 000024  DUP_TOP | 000026  LOAD_GLOBAL 0 (KeyError) | 000028  COMPARE_OP 10 (exception match) | 000030  POP_JUMP_IF_FALSE 42 (to 42) | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_TOP | 000038  POP_EXCEPT | 000040  JUMP_FORWARD 2 (to 44) | 000042  END_FINALLY | 000044  POP_BLOCK | 000046  JUMP_ABSOLUTE 4 (to 4) | 000048  DUP_TOP | 000050  LOAD_GLOBAL 1 (ValueError) | 000052  COMPARE_OP 10 (exception match) | 000054  POP_JUMP_IF_FALSE 66 (to 66) | 000056  POP_TOP | 000058  POP_TOP | 000060  POP_TOP | 000062  POP_EXCEPT | 000064  JUMP_ABSOLUTE 4 (to 4) | 000066  END_FINALLY | 000068  JUMP_ABSOLUTE 4 (to 4) | 000070  JUMP_ABSOLUTE 4 (to 4) | 000072  LOAD_CONST 0 (None) | 000074  RETURN_VALUE | 
def try_quiet(items, run, note):
    # FALLBACK code object 20; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.8, first line 173; 64 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 54 (to 60) | 000006  STORE_FAST 3 (item) | 000008  LOAD_FAST 3 (item) | 000010  POP_JUMP_IF_FALSE 4 (to 4) | 000012  LOAD_FAST 2 (note) | 000014  POP_JUMP_IF_TRUE 4 (to 4) | 000016  SETUP_FINALLY 12 (to 30) | 000018  LOAD_FAST 1 (run) | 000020  LOAD_FAST 3 (item) | 000022  CALL_FUNCTION 1 | 000024  POP_TOP | 000026  POP_BLOCK | 000028  JUMP_FORWARD 20 (to 50) | 000030  DUP_TOP | 000032  LOAD_GLOBAL 0 (AttributeError) | 000034  COMPARE_OP 10 (exception match) | 000036  POP_JUMP_IF_FALSE 48 (to 48) | 000038  POP_TOP | 000040  POP_TOP | 000042  POP_TOP | 000044  POP_EXCEPT | 000046  JUMP_ABSOLUTE 4 (to 4) | 000048  END_FINALLY | 000050  LOAD_FAST 2 (note) | 000052  LOAD_FAST 3 (item) | 000054  CALL_FUNCTION 1 | 000056  POP_TOP | 000058  JUMP_ABSOLUTE 4 (to 4) | 000060  LOAD_CONST 0 (None) | 000062  RETURN_VALUE | 
def with_each(items, lock, run):
    # FALLBACK code object 21; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 185; 54 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 44 (to 50) | 000006  STORE_FAST 3 (item) | 000008  LOAD_FAST 1 (lock) | 000010  SETUP_WITH 30 (to 42) | 000012  POP_TOP | 000014  LOAD_FAST 3 (item) | 000016  POP_JUMP_IF_FALSE 26 (to 26) | 000018  LOAD_FAST 2 (run) | 000020  LOAD_FAST 3 (item) | 000022  CALL_FUNCTION 1 | 000024  POP_TOP | 000026  POP_BLOCK | 000028  BEGIN_FINALLY | 000030  WITH_CLEANUP_START | 000032  WITH_CLEANUP_FINISH | 000034  POP_FINALLY 0 | 000036  JUMP_ABSOLUTE 4 (to 4) | 000038  POP_BLOCK | 000040  BEGIN_FINALLY | 000042  WITH_CLEANUP_START | 000044  WITH_CLEANUP_FINISH | 000046  END_FINALLY | 000048  JUMP_ABSOLUTE 4 (to 4) | 000050  LOAD_CONST 0 (None) | 000052  RETURN_VALUE | 
def with_branch(items, lock, run):
    for item in items:
        if item:
            with lock:
                run(item)
            continue
        run(item)
def inner_while(items, run):
    # FALLBACK code object 23; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.8, first line 202; 30 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 20 (to 26) | 000006  STORE_FAST 2 (item) | 000008  LOAD_FAST 2 (item) | 000010  POP_JUMP_IF_FALSE 4 (to 4) | 000012  LOAD_FAST 1 (run) | 000014  LOAD_FAST 2 (item) | 000016  CALL_FUNCTION 1 | 000018  POP_TOP | 000020  JUMP_ABSOLUTE 8 (to 8) | 000022  JUMP_ABSOLUTE 4 (to 4) | 000024  JUMP_ABSOLUTE 4 (to 4) | 000026  LOAD_CONST 0 (None) | 000028  RETURN_VALUE | 
