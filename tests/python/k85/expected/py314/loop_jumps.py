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
    # FALLBACK code object 9; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 62; 80 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (queue)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 12 (to 40)
    # 000016  NOT_TAKEN
    # 000018  NOP
    # 000020  LOAD_FAST_BORROW 1 (handle)
    # 000022  PUSH_NULL
    # 000024  LOAD_FAST_BORROW 0 (queue)
    # 000026  CALL 1
    # 000034  POP_TOP
    # 000036  JUMP_BACKWARD 19 (to 2)
    # 000040  LOAD_CONST 0 (None)
    # 000042  RETURN_VALUE
    # 000044  PUSH_EXC_INFO
    # 000046  LOAD_GLOBAL 0 (LookupError)
    # 000056  CHECK_EXC_MATCH
    # 000058  POP_JUMP_IF_FALSE 5 (to 72)
    # 000062  NOT_TAKEN
    # 000064  POP_TOP
    # 000066  POP_EXCEPT
    # 000068  JUMP_BACKWARD 35 (to 2)
    # 000072  RERAISE 0
    # 000074  COPY 3
    # 000076  POP_EXCEPT
    # 000078  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 8a 08 16 00 96 0b 25 03 a4 01 25 03
def drain_skip(queue, handle, note):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.14, first line 70; 78 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (queue)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 29 (to 74)
    # 000016  NOT_TAKEN
    # 000018  LOAD_FAST_BORROW 1 (handle)
    # 000020  TO_BOOL
    # 000028  POP_JUMP_IF_FALSE 19 (to 70)
    # 000032  NOT_TAKEN
    # 000034  LOAD_FAST_BORROW 2 (note)
    # 000036  TO_BOOL
    # 000044  POP_JUMP_IF_FALSE 9 (to 66)
    # 000048  NOT_TAKEN
    # 000050  LOAD_FAST_BORROW 2 (note)
    # 000052  PUSH_NULL
    # 000054  LOAD_FAST_BORROW 0 (queue)
    # 000056  CALL 1
    # 000064  POP_TOP
    # 000066  JUMP_BACKWARD 34 (to 2)
    # 000070  LOAD_CONST 0 (None)
    # 000072  RETURN_VALUE
    # 000074  LOAD_CONST 0 (None)
    # 000076  RETURN_VALUE
def drain_else(queue, handle, note):
    while queue:
        if handle:
            note(queue)
        else:
            handle(queue)
        continue
    return None
def guarded(first, second, close):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # finally suite crosses an unprotected effectful continuation
    ...
    # CPython 3.14, first line 86; 104 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (first)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 20 (to 58)
    # 000018  NOT_TAKEN
    # 000020  LOAD_FAST_BORROW 1 (second)
    # 000022  TO_BOOL
    # 000030  POP_JUMP_IF_FALSE 12 (to 58)
    # 000034  NOT_TAKEN
    # 000036  NOP
    # 000038  LOAD_FAST_BORROW 2 (close)
    # 000040  PUSH_NULL
    # 000042  LOAD_FAST_BORROW 0 (first)
    # 000044  CALL 1
    # 000052  POP_TOP
    # 000054  LOAD_SMALL_INT 1
    # 000056  RETURN_VALUE
    # 000058  LOAD_FAST_BORROW 2 (close)
    # 000060  PUSH_NULL
    # 000062  LOAD_FAST_BORROW 0 (first)
    # 000064  CALL 1
    # 000072  POP_TOP
    # 000074  LOAD_CONST 1 (None)
    # 000076  RETURN_VALUE
    # 000078  PUSH_EXC_INFO
    # 000080  LOAD_FAST 2 (close)
    # 000082  PUSH_NULL
    # 000084  LOAD_FAST 0 (first)
    # 000086  CALL 1
    # 000094  POP_TOP
    # 000096  RERAISE 0
    # 000098  COPY 3
    # 000100  POP_EXCEPT
    # 000102  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 07 27 00 8a 07 27 00 a7 0a 31 03
def guarded_pass(first, second, close):
    # FALLBACK code object 13; creation site recovered; body unavailable
    # finally suite crosses an unprotected effectful continuation
    ...
    # CPython 3.14, first line 94; 106 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (first)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 20 (to 58)
    # 000018  NOT_TAKEN
    # 000020  LOAD_FAST_BORROW 1 (second)
    # 000022  TO_BOOL
    # 000030  POP_JUMP_IF_FALSE 12 (to 58)
    # 000034  NOT_TAKEN
    # 000036  NOP
    # 000038  LOAD_FAST_BORROW 2 (close)
    # 000040  PUSH_NULL
    # 000042  LOAD_FAST_BORROW 0 (first)
    # 000044  CALL 1
    # 000052  POP_TOP
    # 000054  LOAD_SMALL_INT 1
    # 000056  RETURN_VALUE
    # 000058  NOP
    # 000060  LOAD_FAST_BORROW 2 (close)
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST_BORROW 0 (first)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  LOAD_CONST 1 (None)
    # 000078  RETURN_VALUE
    # 000080  PUSH_EXC_INFO
    # 000082  LOAD_FAST 2 (close)
    # 000084  PUSH_NULL
    # 000086  LOAD_FAST 0 (first)
    # 000088  CALL 1
    # 000096  POP_TOP
    # 000098  RERAISE 0
    # 000100  COPY 3
    # 000102  POP_EXCEPT
    # 000104  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 07 28 00 8a 07 28 00 a8 0a 32 03
def guarded_nested(first, second, close):
    # FALLBACK code object 14; creation site recovered; body unavailable
    # finally suite crosses an unprotected effectful continuation
    ...
    # CPython 3.14, first line 103; 106 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (first)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 21 (to 60)
    # 000018  NOT_TAKEN
    # 000020  LOAD_FAST_BORROW 1 (second)
    # 000022  TO_BOOL
    # 000030  POP_JUMP_IF_FALSE 12 (to 58)
    # 000034  NOT_TAKEN
    # 000036  NOP
    # 000038  LOAD_FAST_BORROW 2 (close)
    # 000040  PUSH_NULL
    # 000042  LOAD_FAST_BORROW 0 (first)
    # 000044  CALL 1
    # 000052  POP_TOP
    # 000054  LOAD_SMALL_INT 1
    # 000056  RETURN_VALUE
    # 000058  NOP
    # 000060  LOAD_FAST_BORROW 2 (close)
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST_BORROW 0 (first)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  LOAD_CONST 1 (None)
    # 000078  RETURN_VALUE
    # 000080  PUSH_EXC_INFO
    # 000082  LOAD_FAST 2 (close)
    # 000084  PUSH_NULL
    # 000086  LOAD_FAST 0 (first)
    # 000088  CALL 1
    # 000096  POP_TOP
    # 000098  RERAISE 0
    # 000100  COPY 3
    # 000102  POP_EXCEPT
    # 000104  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 07 28 00 8a 07 28 00 9d 01 28 00 a8 0a 32 03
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
        else:
            note(item)
def with_each(items, lock, run):
    # FALLBACK code object 21; creation site recovered; body unavailable
    # exception table differs from the recovered source protection stack (input 27/3/1, source none, node 9)
    ...
    # CPython 3.14, first line 185; 136 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 39 (to 88)
    # 000010  STORE_FAST 3 (item)
    # 000012  LOAD_FAST 1 (lock)
    # 000014  COPY 1
    # 000016  LOAD_SPECIAL 1 (__exit__)
    # 000018  SWAP 2
    # 000020  SWAP 3
    # 000022  LOAD_SPECIAL 0 (__enter__)
    # 000024  CALL 0
    # 000032  POP_TOP
    # 000034  LOAD_FAST_BORROW 3 (item)
    # 000036  TO_BOOL
    # 000044  POP_JUMP_IF_FALSE 9 (to 66)
    # 000048  NOT_TAKEN
    # 000050  LOAD_FAST_BORROW 2 (run)
    # 000052  PUSH_NULL
    # 000054  LOAD_FAST_BORROW 3 (item)
    # 000056  CALL 1
    # 000064  POP_TOP
    # 000066  NOP
    # 000068  LOAD_CONST 0 (None)
    # 000070  LOAD_CONST 0 (None)
    # 000072  LOAD_CONST 0 (None)
    # 000074  CALL 3
    # 000082  POP_TOP
    # 000084  JUMP_BACKWARD 41 (to 6)
    # 000088  END_FOR
    # 000090  POP_ITER
    # 000092  LOAD_CONST 0 (None)
    # 000094  RETURN_VALUE
    # 000096  PUSH_EXC_INFO
    # 000098  WITH_EXCEPT_START
    # 000100  TO_BOOL
    # 000108  POP_JUMP_IF_TRUE 2 (to 116)
    # 000112  NOT_TAKEN
    # 000114  RERAISE 2
    # 000116  POP_TOP
    # 000118  POP_EXCEPT
    # 000120  POP_TOP
    # 000122  POP_TOP
    # 000124  POP_TOP
    # 000126  JUMP_BACKWARD 62 (to 6)
    # 000130  COPY 3
    # 000132  POP_EXCEPT
    # 000134  RERAISE 1
    # exception table: 9 encoded bytes (validated)
    # exception bytes +0: 90 12 30 07 b0 0b 41 01 0b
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
