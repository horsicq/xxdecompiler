# INCOMPLETE Python module; marked fallback bodies are not recovered source
def try_else(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except AttributeError:
            pass
        else:
            log(job)
        continue
    return None
def try_plain(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except AttributeError:
            pass
        continue
    return None
def try_named(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except AttributeError as error:
            log(error)
        continue
    return None
def try_two(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except AttributeError:
            pass
        except KeyError:
            log(job)
        continue
    return None
def try_bare(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except:
            pass
        continue
    return None
def try_in_if(jobs, run, log):
    for job in jobs:
        if job:
            try:
                run(job)
            except AttributeError:
                pass
            continue
    return None
def try_in_if_else(jobs, run, log):
    for job in jobs:
        if job:
            try:
                run(job)
            except AttributeError:
                pass
            continue
        log(job)
    return None
def try_then_more(jobs, run, log):
    for job in jobs:
        if job:
            try:
                run(job)
            except AttributeError:
                pass
            continue
        log(job)
    return None
def try_finally(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        finally:
            log(job)
        continue
def try_except_finally(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            pass
        finally:
            log(job)
        continue
def with_plain(jobs, run, log):
    for job in jobs:
        with job:
            run(job)
def with_named(jobs, run, log):
    for job in jobs:
        with job as held:
            run(held)
def if_plain(jobs, run, log):
    for job in jobs:
        if job:
            run(job)
    return None
def if_else(jobs, run, log):
    for job in jobs:
        if job:
            run(job)
        else:
            log(job)
        pass
    return None
def if_nested(jobs, run, log):
    for job in jobs:
        if job:
            if log:
                run(job)
            continue
    return None
def if_nested_else(jobs, run, log):
    for job in jobs:
        if job:
            if log:
                run(job)
            else:
                log(job)
            continue
    return None
def if_elif(jobs, run, log):
    for job in jobs:
        if job:
            run(job)
        elif log:
            log(job)
        pass
    return None
def if_arms_jump(jobs, run, log):
    for job in jobs:
        if job:
            if run:
                continue
            return None
    return None
def if_arms_return(jobs, run, log):
    for job in jobs:
        if job:
            if run:
                return 1
            return 2
    return None
def if_and(jobs, run, log):
    for job in jobs:
        if job and run:
            log(job)
    return None
def if_or(jobs, run, log):
    for job in jobs:
        if job or run:
            log(job)
    return None
def while_try(jobs, run, log):
    # FALLBACK code object 22; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 200; 42 code bytes
    # 000000  LOAD_FAST 0 (jobs)
    # 000002  POP_JUMP_IF_FALSE 19 (to 38)
    # 000004  SETUP_FINALLY 6 (to 18)
    # 000006  LOAD_FAST 1 (run)
    # 000008  LOAD_FAST 0 (jobs)
    # 000010  CALL_FUNCTION 1
    # 000012  POP_TOP
    # 000014  POP_BLOCK
    # 000016  JUMP_FORWARD 9 (to 36)
    # 000018  DUP_TOP
    # 000020  LOAD_GLOBAL 0 (AttributeError)
    # 000022  JUMP_IF_NOT_EXC_MATCH 17 (to 34)
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  POP_TOP
    # 000030  POP_EXCEPT
    # 000032  JUMP_FORWARD 1 (to 36)
    # 000034  RERAISE 0
    # 000036  JUMP_ABSOLUTE 0 (to 0)
    # 000038  LOAD_CONST 0 (None)
    # 000040  RETURN_VALUE
def while_if(jobs, run, log):
    # FALLBACK code object 23; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.10, first line 209; 22 code bytes
    # 000000  LOAD_FAST 0 (jobs)
    # 000002  POP_JUMP_IF_FALSE 9 (to 18)
    # 000004  LOAD_FAST 1 (run)
    # 000006  POP_JUMP_IF_FALSE 8 (to 16)
    # 000008  LOAD_FAST 2 (log)
    # 000010  LOAD_FAST 0 (jobs)
    # 000012  CALL_FUNCTION 1
    # 000014  POP_TOP
    # 000016  JUMP_ABSOLUTE 0 (to 0)
    # 000018  LOAD_CONST 0 (None)
    # 000020  RETURN_VALUE
def while_true_try(jobs, run, log):
    while True:
        try:
            run(jobs)
        except AttributeError:
            pass
        continue
def while_true_if(jobs, run, log):
    while True:
        if run:
            log(jobs)
        continue
def nested_inner(jobs, run, log):
    for job in jobs:
        for part in job:
            if part:
                run(part)
        log(job)
    return None
def nested_outer(jobs, run, log):
    for job in jobs:
        for part in job:
            run(part)
    return None
def nested_outer_if(jobs, run, log):
    for job in jobs:
        if job:
            for part in job:
                run(part)
    return None
def nested_while(jobs, run, log):
    for job in jobs:
        while job:
            run(job)
    return None
def nested_both(jobs, run, log):
    for job in jobs:
        for part in job:
            try:
                run(part)
            except KeyError:
                pass
            continue
    return None
def for_else(jobs, run, log):
    for job in jobs:
        for part in job:
            run(part)
        log(job)
    return None
def loop_break(jobs, run, log):
    for job in jobs:
        for part in job:
            if part:
                break
    return None
def match_plain(jobs, run, log):
    for job in jobs:
        match job:
            case 1:
                run(job)
            case 2:
                log(job)
        continue
    return None
def match_default(jobs, run, log):
    for job in jobs:
        if job == 1:
            run(job)
        else:
            pass
            log(job)
        pass
    return None
def match_in_if(jobs, run, log):
    for job in jobs:
        if run:
            match job:
                case 1:
                    run(job)
                case 2:
                    log(job)
            continue
    return None
def control_no_continue(jobs, run, log):
    for job in jobs:
        if job and not log:
            try:
                run(job)
            except AttributeError:
                continue
            log(job)
    return None
def control_if(jobs, run, log):
    for job in jobs:
        if job and log:
            run(job)
    return None
def mid_continue(jobs, run, log):
    for job in jobs:
        if job:
            if log:
                run(job)
            continue
        log(job)
    return None
def except_continue(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            continue
        continue
    return None
def except_body_continue(jobs, run, log):
    for job in jobs:
        try:
            run(job)
            continue
        except KeyError:
            pass
        continue
    return None
def in_try(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
            continue
        except KeyError:
            continue
        else:
            break
    return None
def in_with(jobs, run, log):
    for job in jobs:
        with log:
            if job:
                run(job)
            continue
        continue
def in_handler(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            if job:
                log(job)
            continue
    return None
def in_finally(jobs, run, log):
    # FALLBACK code object 44; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.10, first line 397; 60 code bytes
    # 000000  LOAD_FAST 0 (jobs)
    # 000002  GET_ITER
    # 000004  FOR_ITER 25 (to 56)
    # 000006  STORE_FAST 3 (job)
    # 000008  SETUP_FINALLY 12 (to 34)
    # 000010  LOAD_FAST 1 (run)
    # 000012  LOAD_FAST 3 (job)
    # 000014  CALL_FUNCTION 1
    # 000016  POP_TOP
    # 000018  POP_BLOCK
    # 000020  LOAD_FAST 3 (job)
    # 000022  POP_JUMP_IF_FALSE 16 (to 32)
    # 000024  LOAD_FAST 2 (log)
    # 000026  LOAD_FAST 3 (job)
    # 000028  CALL_FUNCTION 1
    # 000030  POP_TOP
    # 000032  JUMP_ABSOLUTE 2 (to 4)
    # 000034  LOAD_FAST 3 (job)
    # 000036  POP_JUMP_IF_FALSE 23 (to 46)
    # 000038  LOAD_FAST 2 (log)
    # 000040  LOAD_FAST 3 (job)
    # 000042  CALL_FUNCTION 1
    # 000044  POP_TOP
    # 000046  POP_TOP
    # 000048  POP_TOP
    # 000050  POP_TOP
    # 000052  POP_EXCEPT
    # 000054  JUMP_ABSOLUTE 2 (to 4)
    # 000056  LOAD_CONST 0 (None)
    # 000058  RETURN_VALUE
def two_continues(jobs, run, log):
    for job in jobs:
        if job:
            if log:
                run(job)
            continue
        if run:
            log(job)
    return None
def async_for(jobs, run, log):
    async def inner():
        async for job in jobs:
            if job:
                run(job)
        return None
    return inner
def comp_if(jobs, run, log):
    for job in jobs:
        if [x for x in job if x]:
            run(job)
    return None
def ternary(jobs, run, log):
    for job in jobs:
        log(run if job else log)
    return None
def boolop(jobs, run, log):
    for job in jobs:
        log(job and run)
    return None
def assert_last(jobs, run, log):
    for job in jobs:
        assert job
    return None
