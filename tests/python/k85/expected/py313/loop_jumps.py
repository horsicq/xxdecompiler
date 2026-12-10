# INCOMPLETE Python module; marked fallback bodies are not recovered source
def keep_marked(items, marked, emit):
    for item in items:
        if not marked(item):
            continue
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
        continue
    return None
def defer_each(items, register):
    for item in items:
        if item:
            register(lambda : item)
        continue
    return None
def lookup_each(self, names):
    for name in names:
        found = self.find(name)
        if not (found and callable(getattr(self, name))):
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
    # CPython 3.13, first line 70; 68 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (queue)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 25 (to 66)
    # 000016  LOAD_FAST 1 (handle)
    # 000018  TO_BOOL
    # 000026  POP_JUMP_IF_FALSE 17 (to 64)
    # 000030  LOAD_FAST 2 (note)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_FALSE 8 (to 60)
    # 000044  LOAD_FAST 2 (note)
    # 000046  PUSH_NULL
    # 000048  LOAD_FAST 0 (queue)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  JUMP_BACKWARD 31 (to 2)
    # 000064  RETURN_CONST 0 (None)
    # 000066  RETURN_CONST 0 (None)
def drain_else(queue, handle, note):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.13, first line 77; 70 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (queue)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 26 (to 68)
    # 000016  LOAD_FAST 1 (handle)
    # 000018  TO_BOOL
    # 000026  POP_JUMP_IF_FALSE 9 (to 48)
    # 000030  LOAD_FAST 2 (note)
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST 0 (queue)
    # 000036  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_FORWARD 8 (to 64)
    # 000048  LOAD_FAST 1 (handle)
    # 000050  PUSH_NULL
    # 000052  LOAD_FAST 0 (queue)
    # 000054  CALL 1
    # 000062  POP_TOP
    # 000064  JUMP_BACKWARD 33 (to 2)
    # 000068  RETURN_CONST 0 (None)
def guarded(first, second, close):
    try:
        if first and second:
            return 1
    finally:
        close(first)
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
    finally:
        close(first)
def nested_report(task, stream):
    try:
        try:
            task.run(stream)
        except KeyError as error:
            task.report(error)
        else:
            task.done()
        pass
    finally:
        stream.close()
    return stream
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
def try_skip_else(items, run, note):
    for item in items:
        if item:
            try:
                run(item)
            except AttributeError:
                pass
            continue
        note(item)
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
def try_quiet(items, run, note):
    for item in items:
        if not item:
            continue
        if note:
            continue
        try:
            run(item)
        except AttributeError:
            continue
        note(item)
def with_each(items, lock, run):
    # FALLBACK code object 21; creation site recovered; body unavailable
    # exception table differs from the recovered source protection stack (input 27/2/1, source none, node 9)
    ...
    # CPython 3.13, first line 185; 112 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 30 (to 70)
    # 000010  STORE_FAST 3 (item)
    # 000012  LOAD_FAST 1 (lock)
    # 000014  BEFORE_WITH
    # 000016  POP_TOP
    # 000018  LOAD_FAST 3 (item)
    # 000020  TO_BOOL
    # 000028  POP_JUMP_IF_FALSE 8 (to 48)
    # 000032  LOAD_FAST 2 (run)
    # 000034  PUSH_NULL
    # 000036  LOAD_FAST 3 (item)
    # 000038  CALL 1
    # 000046  POP_TOP
    # 000048  NOP
    # 000050  LOAD_CONST 0 (None)
    # 000052  LOAD_CONST 0 (None)
    # 000054  LOAD_CONST 0 (None)
    # 000056  CALL 2
    # 000064  POP_TOP
    # 000066  JUMP_BACKWARD 32 (to 6)
    # 000070  END_FOR
    # 000072  POP_TOP
    # 000074  RETURN_CONST 0 (None)
    # 000076  PUSH_EXC_INFO
    # 000078  WITH_EXCEPT_START
    # 000080  TO_BOOL
    # 000088  POP_JUMP_IF_TRUE 1 (to 94)
    # 000092  RERAISE 2
    # 000094  POP_TOP
    # 000096  POP_EXCEPT
    # 000098  POP_TOP
    # 000100  POP_TOP
    # 000102  JUMP_BACKWARD 50 (to 6)
    # 000106  COPY 3
    # 000108  POP_EXCEPT
    # 000110  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 88 11 26 05 a6 0a 35 09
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
        continue
    return None
