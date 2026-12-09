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
        finally:
            log(job)
def call_pass_finally(jobs, run, log):
    for job in jobs:
        try:
            run(job)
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
    # CPython 3.10, first line 68; 52 code bytes
    # 000000  LOAD_FAST 0 (jobs)
    # 000002  GET_ITER
    # 000004  FOR_ITER 21 (to 48)
    # 000006  STORE_FAST 3 (job)
    # 000008  SETUP_FINALLY 14 (to 38)
    # 000010  LOAD_FAST 3 (job)
    # 000012  POP_JUMP_IF_FALSE 11 (to 22)
    # 000014  LOAD_FAST 1 (run)
    # 000016  LOAD_FAST 3 (job)
    # 000018  CALL_FUNCTION 1
    # 000020  POP_TOP
    # 000022  POP_BLOCK
    # 000024  LOAD_FAST 2 (log)
    # 000026  LOAD_FAST 3 (job)
    # 000028  CALL_FUNCTION 1
    # 000030  POP_TOP
    # 000032  POP_TOP
    # 000034  LOAD_CONST 0 (None)
    # 000036  RETURN_VALUE
    # 000038  LOAD_FAST 2 (log)
    # 000040  LOAD_FAST 3 (job)
    # 000042  CALL_FUNCTION 1
    # 000044  POP_TOP
    # 000046  RERAISE 0
    # 000048  LOAD_CONST 0 (None)
    # 000050  RETURN_VALUE
def plain_finally(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
        finally:
            log(job)
def pass_in_finally(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
        finally:
            pass
            log(job)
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
