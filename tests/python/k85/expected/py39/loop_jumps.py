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
    # CPython 3.9, first line 27; 40 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 30 (to 36) | 000006  STORE_FAST 3 (item) | 000008  LOAD_FAST 1 (first) | 000010  POP_JUMP_IF_FALSE 26 (to 26) | 000012  LOAD_FAST 2 (second) | 000014  POP_JUMP_IF_FALSE 4 (to 4) | 000016  LOAD_FAST 1 (first) | 000018  LOAD_FAST 3 (item) | 000020  CALL_FUNCTION 1 | 000022  POP_TOP | 000024  JUMP_ABSOLUTE 4 (to 4) | 000026  LOAD_FAST 2 (second) | 000028  LOAD_FAST 3 (item) | 000030  CALL_FUNCTION 1 | 000032  POP_TOP | 000034  JUMP_ABSOLUTE 4 (to 4) | 000036  LOAD_CONST 0 (None) | 000038  RETURN_VALUE | 
def keep_two_continues(items, first, second):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward conditional edge
    ...
    # CPython 3.9, first line 36; 46 code bytes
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
    try:
        if first and second:
            return 1
    finally:
        close(first)
    return None
def guarded_pass(first, second, close):
    try:
        if first and second:
            return 1
    finally:
        close(first)
    return None
def guarded_nested(first, second, close):
    try:
        if first and second:
            return 1
    finally:
        close(first)
    return None
def nested_report(task, stream):
    # FALLBACK code object 15; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.9, first line 113; 98 code bytes
    # 000000  SETUP_FINALLY 82 (to 84) | 000002  SETUP_FINALLY 14 (to 18) | 000004  LOAD_FAST 0 (task) | 000006  LOAD_METHOD 0 (run) | 000008  LOAD_FAST 1 (stream) | 000010  CALL_METHOD 1 | 000012  POP_TOP | 000014  POP_BLOCK | 000016  JUMP_FORWARD 46 (to 64) | 000018  DUP_TOP | 000020  LOAD_GLOBAL 1 (KeyError) | 000022  JUMP_IF_NOT_EXC_MATCH 62 (to 62) | 000024  POP_TOP | 000026  STORE_FAST 2 (error) | 000028  POP_TOP | 000030  SETUP_FINALLY 22 (to 54) | 000032  LOAD_FAST 0 (task) | 000034  LOAD_METHOD 2 (report) | 000036  LOAD_FAST 2 (error) | 000038  CALL_METHOD 1 | 000040  POP_TOP | 000042  POP_BLOCK | 000044  POP_EXCEPT | 000046  LOAD_CONST 0 (None) | 000048  STORE_FAST 2 (error) | 000050  DELETE_FAST 2 (error) | 000052  JUMP_FORWARD 18 (to 72) | 000054  LOAD_CONST 0 (None) | 000056  STORE_FAST 2 (error) | 000058  DELETE_FAST 2 (error) | 000060  RERAISE | 000062  RERAISE | 000064  LOAD_FAST 0 (task) | 000066  LOAD_METHOD 3 (done) | 000068  CALL_METHOD 0 | 000070  POP_TOP | 000072  POP_BLOCK | 000074  LOAD_FAST 1 (stream) | 000076  LOAD_METHOD 4 (close) | 000078  CALL_METHOD 0 | 000080  POP_TOP | 000082  JUMP_FORWARD 10 (to 94) | 000084  LOAD_FAST 1 (stream) | 000086  LOAD_METHOD 4 (close) | 000088  CALL_METHOD 0 | 000090  POP_TOP | 000092  RERAISE | 000094  LOAD_FAST 1 (stream) | 000096  RETURN_VALUE | 
def nested_quiet(load, note):
    try:
        load()
    except Exception:
        note('missing')
    finally:
        note(0)
    return None
def try_skip(items, run, note):
    # FALLBACK code object 17; creation site recovered; body unavailable
    # legacy handler latch may be a threaded else exit without explicit continue cleanup
    ...
    # CPython 3.9, first line 138; 60 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 50 (to 56) | 000006  STORE_FAST 3 (item) | 000008  LOAD_FAST 3 (item) | 000010  POP_JUMP_IF_FALSE 46 (to 46) | 000012  SETUP_FINALLY 12 (to 26) | 000014  LOAD_FAST 1 (run) | 000016  LOAD_FAST 3 (item) | 000018  CALL_FUNCTION 1 | 000020  POP_TOP | 000022  POP_BLOCK | 000024  JUMP_ABSOLUTE 4 (to 4) | 000026  DUP_TOP | 000028  LOAD_GLOBAL 0 (AttributeError) | 000030  JUMP_IF_NOT_EXC_MATCH 42 (to 42) | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_TOP | 000038  POP_EXCEPT | 000040  JUMP_ABSOLUTE 4 (to 4) | 000042  RERAISE | 000044  JUMP_ABSOLUTE 4 (to 4) | 000046  LOAD_FAST 2 (note) | 000048  LOAD_FAST 3 (item) | 000050  CALL_FUNCTION 1 | 000052  POP_TOP | 000054  JUMP_ABSOLUTE 4 (to 4) | 000056  LOAD_CONST 0 (None) | 000058  RETURN_VALUE | 
def try_skip_else(items, run, note):
    # FALLBACK code object 18; creation site recovered; body unavailable
    # legacy handler latch may be a threaded else exit without explicit continue cleanup
    ...
    # CPython 3.9, first line 149; 62 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 52 (to 58) | 000006  STORE_FAST 3 (item) | 000008  LOAD_FAST 3 (item) | 000010  POP_JUMP_IF_FALSE 48 (to 48) | 000012  SETUP_FINALLY 12 (to 26) | 000014  LOAD_FAST 1 (run) | 000016  LOAD_FAST 3 (item) | 000018  CALL_FUNCTION 1 | 000020  POP_TOP | 000022  POP_BLOCK | 000024  JUMP_ABSOLUTE 4 (to 4) | 000026  DUP_TOP | 000028  LOAD_GLOBAL 0 (AttributeError) | 000030  JUMP_IF_NOT_EXC_MATCH 42 (to 42) | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_TOP | 000038  POP_EXCEPT | 000040  JUMP_ABSOLUTE 4 (to 4) | 000042  RERAISE | 000044  JUMP_ABSOLUTE 4 (to 4) | 000046  JUMP_ABSOLUTE 4 (to 4) | 000048  LOAD_FAST 2 (note) | 000050  LOAD_FAST 3 (item) | 000052  CALL_FUNCTION 1 | 000054  POP_TOP | 000056  JUMP_ABSOLUTE 4 (to 4) | 000058  LOAD_CONST 0 (None) | 000060  RETURN_VALUE | 
def try_nested_skip(items, run, note):
    # FALLBACK code object 19; creation site recovered; body unavailable
    # legacy handler latch may be a threaded else exit without explicit continue cleanup
    ...
    # CPython 3.9, first line 161; 72 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 62 (to 68) | 000006  STORE_FAST 3 (item) | 000008  SETUP_FINALLY 36 (to 46) | 000010  SETUP_FINALLY 12 (to 24) | 000012  LOAD_FAST 1 (run) | 000014  LOAD_FAST 3 (item) | 000016  CALL_FUNCTION 1 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  JUMP_FORWARD 18 (to 42) | 000024  DUP_TOP | 000026  LOAD_GLOBAL 0 (KeyError) | 000028  JUMP_IF_NOT_EXC_MATCH 40 (to 40) | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_EXCEPT | 000038  JUMP_FORWARD 2 (to 42) | 000040  RERAISE | 000042  POP_BLOCK | 000044  JUMP_ABSOLUTE 4 (to 4) | 000046  DUP_TOP | 000048  LOAD_GLOBAL 1 (ValueError) | 000050  JUMP_IF_NOT_EXC_MATCH 62 (to 62) | 000052  POP_TOP | 000054  POP_TOP | 000056  POP_TOP | 000058  POP_EXCEPT | 000060  JUMP_ABSOLUTE 4 (to 4) | 000062  RERAISE | 000064  JUMP_ABSOLUTE 4 (to 4) | 000066  JUMP_ABSOLUTE 4 (to 4) | 000068  LOAD_CONST 0 (None) | 000070  RETURN_VALUE | 
def try_quiet(items, run, note):
    # FALLBACK code object 20; creation site recovered; body unavailable
    # legacy handler latch may be a threaded else exit without explicit continue cleanup
    ...
    # CPython 3.9, first line 173; 62 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 52 (to 58) | 000006  STORE_FAST 3 (item) | 000008  LOAD_FAST 3 (item) | 000010  POP_JUMP_IF_FALSE 4 (to 4) | 000012  LOAD_FAST 2 (note) | 000014  POP_JUMP_IF_TRUE 4 (to 4) | 000016  SETUP_FINALLY 12 (to 30) | 000018  LOAD_FAST 1 (run) | 000020  LOAD_FAST 3 (item) | 000022  CALL_FUNCTION 1 | 000024  POP_TOP | 000026  POP_BLOCK | 000028  JUMP_FORWARD 18 (to 48) | 000030  DUP_TOP | 000032  LOAD_GLOBAL 0 (AttributeError) | 000034  JUMP_IF_NOT_EXC_MATCH 46 (to 46) | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_TOP | 000042  POP_EXCEPT | 000044  JUMP_ABSOLUTE 4 (to 4) | 000046  RERAISE | 000048  LOAD_FAST 2 (note) | 000050  LOAD_FAST 3 (item) | 000052  CALL_FUNCTION 1 | 000054  POP_TOP | 000056  JUMP_ABSOLUTE 4 (to 4) | 000058  LOAD_CONST 0 (None) | 000060  RETURN_VALUE | 
def with_each(items, lock, run):
    # FALLBACK code object 21; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 185; 76 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 66 (to 72) | 000006  STORE_FAST 3 (item) | 000008  LOAD_FAST 1 (lock) | 000010  SETUP_WITH 42 (to 54) | 000012  POP_TOP | 000014  LOAD_FAST 3 (item) | 000016  POP_JUMP_IF_FALSE 26 (to 26) | 000018  LOAD_FAST 2 (run) | 000020  LOAD_FAST 3 (item) | 000022  CALL_FUNCTION 1 | 000024  POP_TOP | 000026  POP_BLOCK | 000028  LOAD_CONST 0 (None) | 000030  DUP_TOP | 000032  DUP_TOP | 000034  CALL_FUNCTION 3 | 000036  POP_TOP | 000038  JUMP_ABSOLUTE 4 (to 4) | 000040  POP_BLOCK | 000042  LOAD_CONST 0 (None) | 000044  DUP_TOP | 000046  DUP_TOP | 000048  CALL_FUNCTION 3 | 000050  POP_TOP | 000052  JUMP_ABSOLUTE 4 (to 4) | 000054  WITH_EXCEPT_START | 000056  POP_JUMP_IF_TRUE 60 (to 60) | 000058  RERAISE | 000060  POP_TOP | 000062  POP_TOP | 000064  POP_TOP | 000066  POP_EXCEPT | 000068  POP_TOP | 000070  JUMP_ABSOLUTE 4 (to 4) | 000072  LOAD_CONST 0 (None) | 000074  RETURN_VALUE | 
def with_branch(items, lock, run):
    # FALLBACK code object 22; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 193; 72 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 62 (to 68) | 000006  STORE_FAST 3 (item) | 000008  LOAD_FAST 3 (item) | 000010  POP_JUMP_IF_FALSE 58 (to 58) | 000012  LOAD_FAST 1 (lock) | 000014  SETUP_WITH 24 (to 40) | 000016  POP_TOP | 000018  LOAD_FAST 2 (run) | 000020  LOAD_FAST 3 (item) | 000022  CALL_FUNCTION 1 | 000024  POP_TOP | 000026  POP_BLOCK | 000028  LOAD_CONST 0 (None) | 000030  DUP_TOP | 000032  DUP_TOP | 000034  CALL_FUNCTION 3 | 000036  POP_TOP | 000038  JUMP_ABSOLUTE 4 (to 4) | 000040  WITH_EXCEPT_START | 000042  POP_JUMP_IF_TRUE 46 (to 46) | 000044  RERAISE | 000046  POP_TOP | 000048  POP_TOP | 000050  POP_TOP | 000052  POP_EXCEPT | 000054  POP_TOP | 000056  JUMP_ABSOLUTE 4 (to 4) | 000058  LOAD_FAST 2 (run) | 000060  LOAD_FAST 3 (item) | 000062  CALL_FUNCTION 1 | 000064  POP_TOP | 000066  JUMP_ABSOLUTE 4 (to 4) | 000068  LOAD_CONST 0 (None) | 000070  RETURN_VALUE | 
def inner_while(items, run):
    # FALLBACK code object 23; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.9, first line 202; 30 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 20 (to 26) | 000006  STORE_FAST 2 (item) | 000008  LOAD_FAST 2 (item) | 000010  POP_JUMP_IF_FALSE 4 (to 4) | 000012  LOAD_FAST 1 (run) | 000014  LOAD_FAST 2 (item) | 000016  CALL_FUNCTION 1 | 000018  POP_TOP | 000020  JUMP_ABSOLUTE 8 (to 8) | 000022  JUMP_ABSOLUTE 4 (to 4) | 000024  JUMP_ABSOLUTE 4 (to 4) | 000026  LOAD_CONST 0 (None) | 000028  RETURN_VALUE | 
