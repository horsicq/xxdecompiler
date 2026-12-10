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
    # CPython 3.11, first line 70; 46 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (queue)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 16 (to 38)
    # 000006  LOAD_FAST 1 (handle)
    # 000008  POP_JUMP_FORWARD_IF_FALSE 16 (to 42)
    # 000010  LOAD_FAST 2 (note)
    # 000012  POP_JUMP_FORWARD_IF_FALSE 11 (to 36)
    # 000014  PUSH_NULL
    # 000016  LOAD_FAST 2 (note)
    # 000018  LOAD_FAST 0 (queue)
    # 000020  PRECALL 1
    # 000024  CALL 1
    # 000034  POP_TOP
    # 000036  JUMP_BACKWARD 18 (to 2)
    # 000038  LOAD_CONST 0 (None)
    # 000040  RETURN_VALUE
    # 000042  LOAD_CONST 0 (None)
    # 000044  RETURN_VALUE
def drain_else(queue, handle, note):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.11, first line 77; 62 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (queue)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 26 (to 58)
    # 000006  LOAD_FAST 1 (handle)
    # 000008  POP_JUMP_FORWARD_IF_FALSE 12 (to 34)
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 2 (note)
    # 000014  LOAD_FAST 0 (queue)
    # 000016  PRECALL 1
    # 000020  CALL 1
    # 000030  POP_TOP
    # 000032  JUMP_FORWARD 11 (to 56)
    # 000034  PUSH_NULL
    # 000036  LOAD_FAST 1 (handle)
    # 000038  LOAD_FAST 0 (queue)
    # 000040  PRECALL 1
    # 000044  CALL 1
    # 000054  POP_TOP
    # 000056  JUMP_BACKWARD 28 (to 2)
    # 000058  LOAD_CONST 0 (None)
    # 000060  RETURN_VALUE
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
    # FALLBACK code object 14; creation site recovered; body unavailable
    # exception table retains a non-raising terminal marker
    ...
    # CPython 3.11, first line 103; 100 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (first)
    # 000006  POP_JUMP_FORWARD_IF_FALSE 17 (to 42)
    # 000008  LOAD_FAST 1 (second)
    # 000010  POP_JUMP_FORWARD_IF_FALSE 14 (to 40)
    # 000012  NOP
    # 000014  PUSH_NULL
    # 000016  LOAD_FAST 2 (close)
    # 000018  LOAD_FAST 0 (first)
    # 000020  PRECALL 1
    # 000024  CALL 1
    # 000034  POP_TOP
    # 000036  LOAD_CONST 1 (1)
    # 000038  RETURN_VALUE
    # 000040  NOP
    # 000042  PUSH_NULL
    # 000044  LOAD_FAST 2 (close)
    # 000046  LOAD_FAST 0 (first)
    # 000048  PRECALL 1
    # 000052  CALL 1
    # 000062  POP_TOP
    # 000064  LOAD_CONST 0 (None)
    # 000066  RETURN_VALUE
    # 000068  PUSH_EXC_INFO
    # 000070  PUSH_NULL
    # 000072  LOAD_FAST 2 (close)
    # 000074  LOAD_FAST 0 (first)
    # 000076  PRECALL 1
    # 000080  CALL 1
    # 000090  POP_TOP
    # 000092  RERAISE 0
    # 000094  COPY 3
    # 000096  POP_EXCEPT
    # 000098  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 04 22 00 94 01 22 00 a2 0d 2f 03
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
    # FALLBACK code object 20; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 173; 104 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 46 (to 100)
    # 000008  STORE_FAST 3 (item)
    # 000010  LOAD_FAST 3 (item)
    # 000012  POP_JUMP_FORWARD_IF_FALSE 42 (to 98)
    # 000014  LOAD_FAST 2 (note)
    # 000016  POP_JUMP_FORWARD_IF_TRUE 40 (to 98)
    # 000018  NOP
    # 000020  PUSH_NULL
    # 000022  LOAD_FAST 1 (run)
    # 000024  LOAD_FAST 3 (item)
    # 000026  PRECALL 1
    # 000030  CALL 1
    # 000040  POP_TOP
    # 000042  PUSH_NULL
    # 000044  LOAD_FAST 2 (note)
    # 000046  LOAD_FAST 3 (item)
    # 000048  PRECALL 1
    # 000052  CALL 1
    # 000062  POP_TOP
    # 000064  JUMP_BACKWARD 30 (to 6)
    # 000066  PUSH_EXC_INFO
    # 000068  LOAD_GLOBAL 0 (AttributeError)
    # 000080  CHECK_EXC_MATCH
    # 000082  POP_JUMP_FORWARD_IF_FALSE 3 (to 90)
    # 000084  POP_TOP
    # 000086  POP_EXCEPT
    # 000088  JUMP_BACKWARD 42 (to 6)
    # 000090  RERAISE 0
    # 000092  COPY 3
    # 000094  POP_EXCEPT
    # 000096  RERAISE 1
    # 000098  JUMP_BACKWARD 47 (to 6)
    # 000100  LOAD_CONST 0 (None)
    # 000102  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 8a 0b 21 02 a1 0a 2e 05 ad 01 2e 05
def with_each(items, lock, run):
    # FALLBACK code object 21; creation site recovered; body unavailable
    # manager marker and following continue have different compiler cleanup jumps
    ...
    # CPython 3.11, first line 185; 96 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 42 (to 92)
    # 000008  STORE_FAST 3 (item)
    # 000010  LOAD_FAST 1 (lock)
    # 000012  BEFORE_WITH
    # 000014  POP_TOP
    # 000016  LOAD_FAST 3 (item)
    # 000018  POP_JUMP_FORWARD_IF_FALSE 11 (to 42)
    # 000020  PUSH_NULL
    # 000022  LOAD_FAST 2 (run)
    # 000024  LOAD_FAST 3 (item)
    # 000026  PRECALL 1
    # 000030  CALL 1
    # 000040  POP_TOP
    # 000042  NOP
    # 000044  LOAD_CONST 0 (None)
    # 000046  LOAD_CONST 0 (None)
    # 000048  LOAD_CONST 0 (None)
    # 000050  PRECALL 2
    # 000054  CALL 2
    # 000064  POP_TOP
    # 000066  JUMP_BACKWARD 31 (to 6)
    # 000068  PUSH_EXC_INFO
    # 000070  WITH_EXCEPT_START
    # 000072  POP_JUMP_FORWARD_IF_TRUE 4 (to 82)
    # 000074  RERAISE 2
    # 000076  COPY 3
    # 000078  POP_EXCEPT
    # 000080  RERAISE 1
    # 000082  POP_TOP
    # 000084  POP_EXCEPT
    # 000086  POP_TOP
    # 000088  POP_TOP
    # 000090  JUMP_BACKWARD 43 (to 6)
    # 000092  LOAD_CONST 0 (None)
    # 000094  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 0f 22 05 a2 04 26 09 a9 01 26 09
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
