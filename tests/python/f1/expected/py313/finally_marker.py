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
    # CPython 3.13, first line 68; 98 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 28 (to 66)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 3 (job)
    # 000016  TO_BOOL
    # 000024  POP_JUMP_IF_FALSE 8 (to 44)
    # 000028  LOAD_FAST 1 (run)
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 3 (job)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  NOP
    # 000046  LOAD_FAST 2 (log)
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST 3 (job)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  POP_TOP
    # 000064  RETURN_CONST 0 (None)
    # 000066  END_FOR
    # 000068  POP_TOP
    # 000070  RETURN_CONST 0 (None)
    # 000072  PUSH_EXC_INFO
    # 000074  LOAD_FAST 2 (log)
    # 000076  PUSH_NULL
    # 000078  LOAD_FAST 3 (job)
    # 000080  CALL 1
    # 000088  POP_TOP
    # 000090  RERAISE 0
    # 000092  COPY 3
    # 000094  POP_EXCEPT
    # 000096  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 0f 24 02 a4 0a 2e 05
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
    # CPython 3.13, first line 87; 100 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 28 (to 66)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 3 (job)
    # 000016  TO_BOOL
    # 000024  POP_JUMP_IF_FALSE 8 (to 44)
    # 000028  LOAD_FAST 1 (run)
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 3 (job)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  NOP
    # 000046  LOAD_FAST 2 (log)
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST 3 (job)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  JUMP_BACKWARD 30 (to 6)
    # 000066  END_FOR
    # 000068  POP_TOP
    # 000070  RETURN_CONST 0 (None)
    # 000072  PUSH_EXC_INFO
    # 000074  NOP
    # 000076  LOAD_FAST 2 (log)
    # 000078  PUSH_NULL
    # 000080  LOAD_FAST 3 (job)
    # 000082  CALL 1
    # 000090  POP_TOP
    # 000092  RERAISE 0
    # 000094  COPY 3
    # 000096  POP_EXCEPT
    # 000098  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 0f 24 02 a4 0b 2f 05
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
