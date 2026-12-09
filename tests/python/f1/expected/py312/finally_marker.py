# INCOMPLETE Python module; marked fallback bodies are not recovered source
def try_in_finally_body(jobs, run, log):
    for job in jobs:
        try:
            try:
                run(job)
            except KeyError:
                pass
            pass
        finally:
            log(job)
def call_continue_finally(jobs, run, log):
    for job in jobs:
        try:
            run(job)
            pass
        finally:
            log(job)
def call_pass_finally(jobs, run, log):
    for job in jobs:
        try:
            run(job)
            pass
        finally:
            log(job)
def if_pass_finally(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
            pass
        finally:
            log(job)
def if_continue_finally(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
            pass
        finally:
            log(job)
def if_continue_finally_more(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
            pass
        finally:
            log(job)
def if_break_finally(jobs, run, log):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 68; 86 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 23 (to 56)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 3 (job)
    # 000016  POP_JUMP_IF_FALSE 8 (to 34)
    # 000018  PUSH_NULL
    # 000020  LOAD_FAST 1 (run)
    # 000022  LOAD_FAST 3 (job)
    # 000024  CALL 1
    # 000032  POP_TOP
    # 000034  NOP
    # 000036  PUSH_NULL
    # 000038  LOAD_FAST 2 (log)
    # 000040  LOAD_FAST 3 (job)
    # 000042  CALL 1
    # 000050  POP_TOP
    # 000052  POP_TOP
    # 000054  RETURN_CONST 0 (None)
    # 000056  END_FOR
    # 000058  RETURN_CONST 0 (None)
    # 000060  PUSH_EXC_INFO
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST 2 (log)
    # 000066  LOAD_FAST 3 (job)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  RERAISE 0
    # 000080  COPY 3
    # 000082  POP_EXCEPT
    # 000084  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 0a 1e 02 9e 0a 28 05
def plain_finally(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
        finally:
            log(job)
def pass_in_finally(jobs, run, log):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.12, first line 87; 86 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 22 (to 54)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 3 (job)
    # 000016  POP_JUMP_IF_FALSE 8 (to 34)
    # 000018  PUSH_NULL
    # 000020  LOAD_FAST 1 (run)
    # 000022  LOAD_FAST 3 (job)
    # 000024  CALL 1
    # 000032  POP_TOP
    # 000034  NOP
    # 000036  PUSH_NULL
    # 000038  LOAD_FAST 2 (log)
    # 000040  LOAD_FAST 3 (job)
    # 000042  CALL 1
    # 000050  POP_TOP
    # 000052  JUMP_BACKWARD 24 (to 6)
    # 000054  END_FOR
    # 000056  RETURN_CONST 0 (None)
    # 000058  PUSH_EXC_INFO
    # 000060  NOP
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST 2 (log)
    # 000066  LOAD_FAST 3 (job)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  RERAISE 0
    # 000080  COPY 3
    # 000082  POP_EXCEPT
    # 000084  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 0a 1d 02 9d 0b 28 05
def no_loop_pass_finally(job, run, log):
    try:
        if job:
            run(job)
        pass
    finally:
        log(job)
def nested_raise(load, note):
    global flag
    flag = True
    try:
        from zlib import decompress
    except Exception:
        note('unavailable')
        raise ValueError('no')
    finally:
        flag = False
    note('ok')
    return decompress
def nested_pass(load, note):
    try:
        load()
    except Exception:
        note('unavailable')
    finally:
        note(0)
def nested_pass_after(load, note):
    try:
        try:
            load()
        except Exception:
            note('unavailable')
        pass
    finally:
        note(0)
