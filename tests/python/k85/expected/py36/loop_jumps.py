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
    # CPython 3.6, first line 27; 44 code bytes
    # 000000  SETUP_LOOP 38 (to 40) | 000002  LOAD_FAST 0 (items) | 000004  GET_ITER | 000006  FOR_ITER 30 (to 38) | 000008  STORE_FAST 3 (item) | 000010  LOAD_FAST 1 (first) | 000012  POP_JUMP_IF_FALSE 28 (to 28) | 000014  LOAD_FAST 2 (second) | 000016  POP_JUMP_IF_FALSE 6 (to 6) | 000018  LOAD_FAST 1 (first) | 000020  LOAD_FAST 3 (item) | 000022  CALL_FUNCTION 1 | 000024  POP_TOP | 000026  JUMP_ABSOLUTE 6 (to 6) | 000028  LOAD_FAST 2 (second) | 000030  LOAD_FAST 3 (item) | 000032  CALL_FUNCTION 1 | 000034  POP_TOP | 000036  JUMP_ABSOLUTE 6 (to 6) | 000038  POP_BLOCK | 000040  LOAD_CONST 0 (None) | 000042  RETURN_VALUE | 
def keep_two_continues(items, first, second):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward conditional edge
    ...
    # CPython 3.6, first line 36; 50 code bytes
    # 000000  SETUP_LOOP 44 (to 46) | 000002  LOAD_FAST 0 (items) | 000004  GET_ITER | 000006  FOR_ITER 36 (to 44) | 000008  STORE_FAST 3 (item) | 000010  LOAD_FAST 3 (item) | 000012  POP_JUMP_IF_FALSE 28 (to 28) | 000014  LOAD_FAST 2 (second) | 000016  POP_JUMP_IF_FALSE 6 (to 6) | 000018  LOAD_FAST 1 (first) | 000020  LOAD_FAST 3 (item) | 000022  CALL_FUNCTION 1 | 000024  POP_TOP | 000026  JUMP_ABSOLUTE 6 (to 6) | 000028  LOAD_FAST 1 (first) | 000030  POP_JUMP_IF_FALSE 6 (to 6) | 000032  LOAD_FAST 2 (second) | 000034  LOAD_FAST 3 (item) | 000036  CALL_FUNCTION 1 | 000038  POP_TOP | 000040  JUMP_ABSOLUTE 6 (to 6) | 000042  JUMP_ABSOLUTE 6 (to 6) | 000044  POP_BLOCK | 000046  LOAD_CONST 0 (None) | 000048  RETURN_VALUE | 
def defer_each(items, register):
    for item in items:
        if item:
            register(lambda : item)
            continue
    return None
def lookup_each(self, names):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # 3.6 whole-test not keeps a value-level UNARY_NOT that its peephole pass folds into the jump
    ...
    # CPython 3.6, first line 54; 68 code bytes
    # 000000  SETUP_LOOP 62 (to 64) | 000002  LOAD_FAST 1 (names) | 000004  GET_ITER | 000006  FOR_ITER 54 (to 62) | 000008  STORE_FAST 2 (name) | 000010  LOAD_FAST 0 (self) | 000012  LOAD_ATTR 0 (find) | 000014  LOAD_FAST 2 (name) | 000016  CALL_FUNCTION 1 | 000018  STORE_FAST 3 (found) | 000020  LOAD_FAST 3 (found) | 000022  UNARY_NOT | 000024  POP_JUMP_IF_TRUE 6 (to 6) | 000026  LOAD_GLOBAL 1 (callable) | 000028  LOAD_GLOBAL 2 (getattr) | 000030  LOAD_FAST 0 (self) | 000032  LOAD_FAST 2 (name) | 000034  CALL_FUNCTION 2 | 000036  CALL_FUNCTION 1 | 000038  UNARY_NOT | 000040  POP_JUMP_IF_FALSE 44 (to 44) | 000042  JUMP_ABSOLUTE 6 (to 6) | 000044  LOAD_CONST 0 (None) | 000046  LOAD_FAST 0 (self) | 000048  LOAD_ATTR 3 (table) | 000050  LOAD_FAST 3 (found) | 000052  LOAD_ATTR 4 (group) | 000054  LOAD_CONST 1 (key) | 000056  CALL_FUNCTION 1 | 000058  STORE_SUBSCR | 000060  JUMP_ABSOLUTE 6 (to 6) | 000062  POP_BLOCK | 000064  LOAD_CONST 0 (None) | 000066  RETURN_VALUE | 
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
def guarded_pass(first, second, close):
    try:
        if first and second:
            return 1
    finally:
        close(first)
def guarded_nested(first, second, close):
    try:
        if first and second:
            return 1
    finally:
        close(first)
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
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.6, first line 138; 66 code bytes
    # 000000  SETUP_LOOP 60 (to 62) | 000002  LOAD_FAST 0 (items) | 000004  GET_ITER | 000006  FOR_ITER 52 (to 60) | 000008  STORE_FAST 3 (item) | 000010  LOAD_FAST 3 (item) | 000012  POP_JUMP_IF_FALSE 50 (to 50) | 000014  SETUP_EXCEPT 12 (to 28) | 000016  LOAD_FAST 1 (run) | 000018  LOAD_FAST 3 (item) | 000020  CALL_FUNCTION 1 | 000022  POP_TOP | 000024  POP_BLOCK | 000026  JUMP_ABSOLUTE 6 (to 6) | 000028  DUP_TOP | 000030  LOAD_GLOBAL 0 (AttributeError) | 000032  COMPARE_OP 10 (exception match) | 000034  POP_JUMP_IF_FALSE 46 (to 46) | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_TOP | 000042  POP_EXCEPT | 000044  JUMP_ABSOLUTE 6 (to 6) | 000046  END_FINALLY | 000048  JUMP_ABSOLUTE 6 (to 6) | 000050  LOAD_FAST 2 (note) | 000052  LOAD_FAST 3 (item) | 000054  CALL_FUNCTION 1 | 000056  POP_TOP | 000058  JUMP_ABSOLUTE 6 (to 6) | 000060  POP_BLOCK | 000062  LOAD_CONST 0 (None) | 000064  RETURN_VALUE | 
def try_skip_else(items, run, note):
    # FALLBACK code object 18; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.6, first line 149; 68 code bytes
    # 000000  SETUP_LOOP 62 (to 64) | 000002  LOAD_FAST 0 (items) | 000004  GET_ITER | 000006  FOR_ITER 54 (to 62) | 000008  STORE_FAST 3 (item) | 000010  LOAD_FAST 3 (item) | 000012  POP_JUMP_IF_FALSE 52 (to 52) | 000014  SETUP_EXCEPT 12 (to 28) | 000016  LOAD_FAST 1 (run) | 000018  LOAD_FAST 3 (item) | 000020  CALL_FUNCTION 1 | 000022  POP_TOP | 000024  POP_BLOCK | 000026  JUMP_ABSOLUTE 6 (to 6) | 000028  DUP_TOP | 000030  LOAD_GLOBAL 0 (AttributeError) | 000032  COMPARE_OP 10 (exception match) | 000034  POP_JUMP_IF_FALSE 46 (to 46) | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_TOP | 000042  POP_EXCEPT | 000044  JUMP_ABSOLUTE 6 (to 6) | 000046  END_FINALLY | 000048  JUMP_ABSOLUTE 6 (to 6) | 000050  JUMP_ABSOLUTE 6 (to 6) | 000052  LOAD_FAST 2 (note) | 000054  LOAD_FAST 3 (item) | 000056  CALL_FUNCTION 1 | 000058  POP_TOP | 000060  JUMP_ABSOLUTE 6 (to 6) | 000062  POP_BLOCK | 000064  LOAD_CONST 0 (None) | 000066  RETURN_VALUE | 
def try_nested_skip(items, run, note):
    # FALLBACK code object 19; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.6, first line 161; 80 code bytes
    # 000000  SETUP_LOOP 74 (to 76) | 000002  LOAD_FAST 0 (items) | 000004  GET_ITER | 000006  FOR_ITER 66 (to 74) | 000008  STORE_FAST 3 (item) | 000010  SETUP_EXCEPT 38 (to 50) | 000012  SETUP_EXCEPT 12 (to 26) | 000014  LOAD_FAST 1 (run) | 000016  LOAD_FAST 3 (item) | 000018  CALL_FUNCTION 1 | 000020  POP_TOP | 000022  POP_BLOCK | 000024  JUMP_FORWARD 20 (to 46) | 000026  DUP_TOP | 000028  LOAD_GLOBAL 0 (KeyError) | 000030  COMPARE_OP 10 (exception match) | 000032  POP_JUMP_IF_FALSE 44 (to 44) | 000034  POP_TOP | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_EXCEPT | 000042  JUMP_FORWARD 2 (to 46) | 000044  END_FINALLY | 000046  POP_BLOCK | 000048  JUMP_ABSOLUTE 6 (to 6) | 000050  DUP_TOP | 000052  LOAD_GLOBAL 1 (ValueError) | 000054  COMPARE_OP 10 (exception match) | 000056  POP_JUMP_IF_FALSE 68 (to 68) | 000058  POP_TOP | 000060  POP_TOP | 000062  POP_TOP | 000064  POP_EXCEPT | 000066  JUMP_ABSOLUTE 6 (to 6) | 000068  END_FINALLY | 000070  JUMP_ABSOLUTE 6 (to 6) | 000072  JUMP_ABSOLUTE 6 (to 6) | 000074  POP_BLOCK | 000076  LOAD_CONST 0 (None) | 000078  RETURN_VALUE | 
def try_quiet(items, run, note):
    for item in items:
        if item:
            if not note:
                try:
                    run(item)
                except AttributeError:
                    pass
                else:
                    note(item)
    return None
def with_each(items, lock, run):
    # FALLBACK code object 21; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.6, first line 185; 48 code bytes
    # 000000  SETUP_LOOP 42 (to 44) | 000002  LOAD_FAST 0 (items) | 000004  GET_ITER | 000006  FOR_ITER 34 (to 42) | 000008  STORE_FAST 3 (item) | 000010  LOAD_FAST 1 (lock) | 000012  SETUP_WITH 20 (to 34) | 000014  POP_TOP | 000016  LOAD_FAST 3 (item) | 000018  POP_JUMP_IF_FALSE 28 (to 28) | 000020  LOAD_FAST 2 (run) | 000022  LOAD_FAST 3 (item) | 000024  CALL_FUNCTION 1 | 000026  POP_TOP | 000028  CONTINUE_LOOP 6 (to 6) | 000030  POP_BLOCK | 000032  LOAD_CONST 0 (None) | 000034  WITH_CLEANUP_START | 000036  WITH_CLEANUP_FINISH | 000038  END_FINALLY | 000040  JUMP_ABSOLUTE 6 (to 6) | 000042  POP_BLOCK | 000044  LOAD_CONST 0 (None) | 000046  RETURN_VALUE | 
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
