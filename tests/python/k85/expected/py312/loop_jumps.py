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
    # CPython 3.12, first line 70; 36 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (queue)
    # 000004  POP_JUMP_IF_FALSE 14 (to 34)
    # 000006  LOAD_FAST 1 (handle)
    # 000008  POP_JUMP_IF_FALSE 11 (to 32)
    # 000010  LOAD_FAST 2 (note)
    # 000012  POP_JUMP_IF_FALSE 8 (to 30)
    # 000014  PUSH_NULL
    # 000016  LOAD_FAST 2 (note)
    # 000018  LOAD_FAST 0 (queue)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  JUMP_BACKWARD 15 (to 2)
    # 000032  RETURN_CONST 0 (None)
    # 000034  RETURN_CONST 0 (None)
def drain_else(queue, handle, note):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.12, first line 77; 48 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (queue)
    # 000004  POP_JUMP_IF_FALSE 20 (to 46)
    # 000006  LOAD_FAST 1 (handle)
    # 000008  POP_JUMP_IF_FALSE 9 (to 28)
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 2 (note)
    # 000014  LOAD_FAST 0 (queue)
    # 000016  CALL 1
    # 000024  POP_TOP
    # 000026  JUMP_FORWARD 8 (to 44)
    # 000028  PUSH_NULL
    # 000030  LOAD_FAST 1 (handle)
    # 000032  LOAD_FAST 0 (queue)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  JUMP_BACKWARD 22 (to 2)
    # 000046  RETURN_CONST 0 (None)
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
    # exception table differs from the recovered source protection stack (input 25/2/1, source none, node 9)
    ...
    # CPython 3.12, first line 185; 86 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 24 (to 58)
    # 000010  STORE_FAST 3 (item)
    # 000012  LOAD_FAST 1 (lock)
    # 000014  BEFORE_WITH
    # 000016  POP_TOP
    # 000018  LOAD_FAST 3 (item)
    # 000020  POP_JUMP_IF_FALSE 8 (to 38)
    # 000022  PUSH_NULL
    # 000024  LOAD_FAST 2 (run)
    # 000026  LOAD_FAST 3 (item)
    # 000028  CALL 1
    # 000036  POP_TOP
    # 000038  NOP
    # 000040  LOAD_CONST 0 (None)
    # 000042  LOAD_CONST 0 (None)
    # 000044  LOAD_CONST 0 (None)
    # 000046  CALL 2
    # 000054  POP_TOP
    # 000056  JUMP_BACKWARD 26 (to 6)
    # 000058  END_FOR
    # 000060  RETURN_CONST 0 (None)
    # 000062  PUSH_EXC_INFO
    # 000064  WITH_EXCEPT_START
    # 000066  POP_JUMP_IF_TRUE 1 (to 70)
    # 000068  RERAISE 2
    # 000070  POP_TOP
    # 000072  POP_EXCEPT
    # 000074  POP_TOP
    # 000076  POP_TOP
    # 000078  JUMP_BACKWARD 37 (to 6)
    # 000080  COPY 3
    # 000082  POP_EXCEPT
    # 000084  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 88 0c 1f 05 9f 05 28 09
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
