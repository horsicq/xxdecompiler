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
    return None
def keep_nested(items, first, second):
    for item in items:
        if first:
            if second:
                first(item)
            continue
        second(item)
    return None
def keep_two_continues(items, first, second):
    for item in items:
        if item:
            if second:
                first(item)
            continue
        if first:
            second(item)
    return None
def defer_each(items, register):
    for item in items:
        if item:
            register(lambda : item)
    return None
def lookup_each(self, names):
    for name in names:
        found = self.find(name)
        if not found or not callable(getattr(self, name)):
            continue
        self.table[found.group('key')] = None
    return None
def drain(queue, handle):
    while queue:
        try:
            handle(queue)
        except LookupError:
            pass
def drain_skip(queue, handle, note):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.10, first line 70; 30 code bytes
    # 000000  LOAD_FAST 0 (queue)
    # 000002  POP_JUMP_IF_FALSE 11 (to 22)
    # 000004  LOAD_FAST 1 (handle)
    # 000006  POP_JUMP_IF_FALSE 13 (to 26)
    # 000008  LOAD_FAST 2 (note)
    # 000010  POP_JUMP_IF_FALSE 10 (to 20)
    # 000012  LOAD_FAST 2 (note)
    # 000014  LOAD_FAST 0 (queue)
    # 000016  CALL_FUNCTION 1
    # 000018  POP_TOP
    # 000020  JUMP_ABSOLUTE 0 (to 0)
    # 000022  LOAD_CONST 0 (None)
    # 000024  RETURN_VALUE
    # 000026  LOAD_CONST 0 (None)
    # 000028  RETURN_VALUE
def drain_else(queue, handle, note):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.10, first line 77; 32 code bytes
    # 000000  LOAD_FAST 0 (queue)
    # 000002  POP_JUMP_IF_FALSE 14 (to 28)
    # 000004  LOAD_FAST 1 (handle)
    # 000006  POP_JUMP_IF_FALSE 9 (to 18)
    # 000008  LOAD_FAST 2 (note)
    # 000010  LOAD_FAST 0 (queue)
    # 000012  CALL_FUNCTION 1
    # 000014  POP_TOP
    # 000016  JUMP_FORWARD 4 (to 26)
    # 000018  LOAD_FAST 1 (handle)
    # 000020  LOAD_FAST 0 (queue)
    # 000022  CALL_FUNCTION 1
    # 000024  POP_TOP
    # 000026  JUMP_ABSOLUTE 0 (to 0)
    # 000028  LOAD_CONST 0 (None)
    # 000030  RETURN_VALUE
def guarded(first, second, close):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 86; 62 code bytes
    # 000000  SETUP_FINALLY 25 (to 52)
    # 000002  LOAD_FAST 0 (first)
    # 000004  POP_JUMP_IF_FALSE 12 (to 24)
    # 000006  LOAD_FAST 1 (second)
    # 000008  POP_JUMP_IF_FALSE 19 (to 38)
    # 000010  POP_BLOCK
    # 000012  LOAD_FAST 2 (close)
    # 000014  LOAD_FAST 0 (first)
    # 000016  CALL_FUNCTION 1
    # 000018  POP_TOP
    # 000020  LOAD_CONST 1 (1)
    # 000022  RETURN_VALUE
    # 000024  POP_BLOCK
    # 000026  LOAD_FAST 2 (close)
    # 000028  LOAD_FAST 0 (first)
    # 000030  CALL_FUNCTION 1
    # 000032  POP_TOP
    # 000034  LOAD_CONST 0 (None)
    # 000036  RETURN_VALUE
    # 000038  POP_BLOCK
    # 000040  LOAD_FAST 2 (close)
    # 000042  LOAD_FAST 0 (first)
    # 000044  CALL_FUNCTION 1
    # 000046  POP_TOP
    # 000048  LOAD_CONST 0 (None)
    # 000050  RETURN_VALUE
    # 000052  LOAD_FAST 2 (close)
    # 000054  LOAD_FAST 0 (first)
    # 000056  CALL_FUNCTION 1
    # 000058  POP_TOP
    # 000060  RERAISE 0
def guarded_pass(first, second, close):
    try:
        if first and second:
            return 1
        pass
    finally:
        close(first)
def guarded_nested(first, second, close):
    try:
        if first:
            if second:
                return 1
            pass
            return None
    finally:
        close(first)
def nested_report(task, stream):
    # FALLBACK code object 15; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.10, first line 113; 96 code bytes
    # 000000  SETUP_FINALLY 42 (to 86)
    # 000002  SETUP_FINALLY 7 (to 18)
    # 000004  LOAD_FAST 0 (task)
    # 000006  LOAD_METHOD 0 (run)
    # 000008  LOAD_FAST 1 (stream)
    # 000010  CALL_METHOD 1
    # 000012  POP_TOP
    # 000014  POP_BLOCK
    # 000016  JUMP_FORWARD 23 (to 64)
    # 000018  DUP_TOP
    # 000020  LOAD_GLOBAL 1 (KeyError)
    # 000022  JUMP_IF_NOT_EXC_MATCH 31 (to 62)
    # 000024  POP_TOP
    # 000026  STORE_FAST 2 (error)
    # 000028  POP_TOP
    # 000030  SETUP_FINALLY 11 (to 54)
    # 000032  LOAD_FAST 0 (task)
    # 000034  LOAD_METHOD 2 (report)
    # 000036  LOAD_FAST 2 (error)
    # 000038  CALL_METHOD 1
    # 000040  POP_TOP
    # 000042  POP_BLOCK
    # 000044  POP_EXCEPT
    # 000046  LOAD_CONST 0 (None)
    # 000048  STORE_FAST 2 (error)
    # 000050  DELETE_FAST 2 (error)
    # 000052  JUMP_FORWARD 9 (to 72)
    # 000054  LOAD_CONST 0 (None)
    # 000056  STORE_FAST 2 (error)
    # 000058  DELETE_FAST 2 (error)
    # 000060  RERAISE 1
    # 000062  RERAISE 0
    # 000064  LOAD_FAST 0 (task)
    # 000066  LOAD_METHOD 3 (done)
    # 000068  CALL_METHOD 0
    # 000070  POP_TOP
    # 000072  POP_BLOCK
    # 000074  LOAD_FAST 1 (stream)
    # 000076  LOAD_METHOD 4 (close)
    # 000078  CALL_METHOD 0
    # 000080  POP_TOP
    # 000082  LOAD_FAST 1 (stream)
    # 000084  RETURN_VALUE
    # 000086  LOAD_FAST 1 (stream)
    # 000088  LOAD_METHOD 4 (close)
    # 000090  CALL_METHOD 0
    # 000092  POP_TOP
    # 000094  RERAISE 0
def nested_quiet(load, note):
    try:
        try:
            load()
        except Exception:
            note('missing')
        pass
    finally:
        note(0)
def try_skip(items, run, note):
    for item in items:
        if item:
            try:
                run(item)
            except AttributeError:
                pass
            continue
        note(item)
    return None
def try_skip_else(items, run, note):
    for item in items:
        if item:
            try:
                run(item)
            except AttributeError:
                pass
            continue
        note(item)
    return None
def try_nested_skip(items, run, note):
    for item in items:
        try:
            try:
                run(item)
            except KeyError:
                pass
        except ValueError:
            pass
        continue
    return None
def try_quiet(items, run, note):
    for item in items:
        if item and not note:
            try:
                run(item)
            except AttributeError:
                continue
            note(item)
    return None
def with_each(items, lock, run):
    for item in items:
        with lock:
            if item:
                run(item)
            continue
        continue
def with_branch(items, lock, run):
    for item in items:
        if item:
            with lock:
                run(item)
            continue
        run(item)
def inner_while(items, run):
    for item in items:
        while item:
            run(item)
    return None
