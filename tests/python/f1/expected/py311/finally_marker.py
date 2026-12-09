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
    # CPython 3.11, first line 68; 104 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 46 (to 100)
    # 000008  STORE_FAST 3 (job)
    # 000010  NOP
    # 000012  LOAD_FAST 3 (job)
    # 000014  POP_JUMP_FORWARD_IF_FALSE 11 (to 38)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 1 (run)
    # 000020  LOAD_FAST 3 (job)
    # 000022  PRECALL 1
    # 000026  CALL 1
    # 000036  POP_TOP
    # 000038  NOP
    # 000040  PUSH_NULL
    # 000042  LOAD_FAST 2 (log)
    # 000044  LOAD_FAST 3 (job)
    # 000046  PRECALL 1
    # 000050  CALL 1
    # 000060  POP_TOP
    # 000062  POP_TOP
    # 000064  LOAD_CONST 0 (None)
    # 000066  RETURN_VALUE
    # 000068  PUSH_EXC_INFO
    # 000070  PUSH_NULL
    # 000072  LOAD_FAST 2 (log)
    # 000074  LOAD_FAST 3 (job)
    # 000076  PRECALL 1
    # 000080  CALL 1
    # 000090  POP_TOP
    # 000092  RERAISE 0
    # 000094  COPY 3
    # 000096  POP_EXCEPT
    # 000098  RERAISE 1
    # 000100  LOAD_CONST 0 (None)
    # 000102  RETURN_VALUE
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 86 0d 22 02 a2 0d 2f 05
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
    # CPython 3.11, first line 87; 102 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 45 (to 98)
    # 000008  STORE_FAST 3 (job)
    # 000010  NOP
    # 000012  LOAD_FAST 3 (job)
    # 000014  POP_JUMP_FORWARD_IF_FALSE 11 (to 38)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 1 (run)
    # 000020  LOAD_FAST 3 (job)
    # 000022  PRECALL 1
    # 000026  CALL 1
    # 000036  POP_TOP
    # 000038  NOP
    # 000040  PUSH_NULL
    # 000042  LOAD_FAST 2 (log)
    # 000044  LOAD_FAST 3 (job)
    # 000046  PRECALL 1
    # 000050  CALL 1
    # 000060  POP_TOP
    # 000062  JUMP_BACKWARD 29 (to 6)
    # 000064  PUSH_EXC_INFO
    # 000066  NOP
    # 000068  PUSH_NULL
    # 000070  LOAD_FAST 2 (log)
    # 000072  LOAD_FAST 3 (job)
    # 000074  PRECALL 1
    # 000078  CALL 1
    # 000088  POP_TOP
    # 000090  RERAISE 0
    # 000092  COPY 3
    # 000094  POP_EXCEPT
    # 000096  RERAISE 1
    # 000098  LOAD_CONST 0 (None)
    # 000100  RETURN_VALUE
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 86 0d 20 02 a0 0e 2e 05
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
