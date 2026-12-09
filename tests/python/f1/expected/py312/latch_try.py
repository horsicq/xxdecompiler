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
def try_plain(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except AttributeError:
            pass
        continue
def try_named(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except AttributeError as error:
            log(error)
        continue
def try_two(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except AttributeError:
            pass
        except KeyError:
            log(job)
        continue
def try_bare(jobs, run, log):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # bare-handler loop exit scheduling requires provenance
    ...
    # CPython 3.12, first line 47; 50 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 11 (to 32)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  PUSH_NULL
    # 000016  LOAD_FAST 1 (run)
    # 000018  LOAD_FAST 3 (job)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  JUMP_BACKWARD 13 (to 6)
    # 000032  END_FOR
    # 000034  RETURN_CONST 0 (None)
    # 000036  PUSH_EXC_INFO
    # 000038  POP_TOP
    # 000040  POP_EXCEPT
    # 000042  JUMP_BACKWARD 7 (to 30)
    # 000044  COPY 3
    # 000046  POP_EXCEPT
    # 000048  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 08 12 02 92 02 16 05
def try_in_if(jobs, run, log):
    for job in jobs:
        if not job:
            continue
        try:
            run(job)
        except AttributeError:
            pass
        continue
def try_in_if_else(jobs, run, log):
    for job in jobs:
        if job:
            try:
                run(job)
            except AttributeError:
                pass
            continue
        log(job)
def try_then_more(jobs, run, log):
    for job in jobs:
        if job:
            try:
                run(job)
            except AttributeError:
                pass
            continue
        log(job)
def try_finally(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        finally:
            log(job)
def try_except_finally(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            pass
        finally:
            log(job)
def with_plain(jobs, run, log):
    for job in jobs:
        with job:
            run(job)
        continue
def with_named(jobs, run, log):
    for job in jobs:
        with job as held:
            run(held)
        continue
def if_plain(jobs, run, log):
    for job in jobs:
        if job:
            run(job)
        continue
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
        if not job:
            continue
        if log:
            run(job)
        continue
    return None
def if_nested_else(jobs, run, log):
    for job in jobs:
        if not job:
            continue
        if log:
            run(job)
        else:
            log(job)
        pass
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
        continue
    return None
def if_arms_return(jobs, run, log):
    for job in jobs:
        if job:
            if run:
                return 1
            return 2
        continue
    return None
def if_and(jobs, run, log):
    for job in jobs:
        if job and run:
            log(job)
        continue
    return None
def if_or(jobs, run, log):
    for job in jobs:
        if job or run:
            log(job)
        continue
    return None
def while_try(jobs, run, log):
    # FALLBACK code object 22; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 200; 58 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_IF_FALSE 10 (to 26)
    # 000006  NOP
    # 000008  PUSH_NULL
    # 000010  LOAD_FAST 1 (run)
    # 000012  LOAD_FAST 0 (jobs)
    # 000014  CALL 1
    # 000022  POP_TOP
    # 000024  JUMP_BACKWARD 12 (to 2)
    # 000026  RETURN_CONST 0 (None)
    # 000028  PUSH_EXC_INFO
    # 000030  LOAD_GLOBAL 0 (AttributeError)
    # 000040  CHECK_EXC_MATCH
    # 000042  POP_JUMP_IF_FALSE 3 (to 50)
    # 000044  POP_TOP
    # 000046  POP_EXCEPT
    # 000048  JUMP_BACKWARD 13 (to 24)
    # 000050  RERAISE 0
    # 000052  COPY 3
    # 000054  POP_EXCEPT
    # 000056  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 84 08 0e 00 8e 09 1a 03 99 01 1a 03
def while_if(jobs, run, log):
    # FALLBACK code object 23; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.12, first line 209; 30 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_IF_FALSE 11 (to 28)
    # 000006  LOAD_FAST 1 (run)
    # 000008  POP_JUMP_IF_FALSE 8 (to 26)
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 2 (log)
    # 000014  LOAD_FAST 0 (jobs)
    # 000016  CALL 1
    # 000024  POP_TOP
    # 000026  JUMP_BACKWARD 13 (to 2)
    # 000028  RETURN_CONST 0 (None)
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
            continue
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
        continue
    return None
def nested_while(jobs, run, log):
    for job in jobs:
        while job:
            run(job)
        continue
    return None
def nested_both(jobs, run, log):
    for job in jobs:
        for part in job:
            try:
                run(part)
            except KeyError:
                pass
            continue
def for_else(jobs, run, log):
    for job in jobs:
        for part in job:
            run(part)
        log(job)
    return None
def loop_break(jobs, run, log):
    for job in jobs:
        for part in job:
            if not part:
                continue
            break
        continue
    return None
def match_plain(jobs, run, log):
    # FALLBACK code object 33; creation site recovered; body unavailable
    # match pattern stack operation is not modelled faithfully
    ...
    # CPython 3.12, first line 291; 74 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 30 (to 70)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  COPY 1
    # 000016  LOAD_CONST 1 (1)
    # 000018  COMPARE_OP 40 (==)
    # 000022  POP_JUMP_IF_FALSE 10 (to 44)
    # 000024  POP_TOP
    # 000026  PUSH_NULL
    # 000028  LOAD_FAST 1 (run)
    # 000030  LOAD_FAST 3 (job)
    # 000032  CALL 1
    # 000040  POP_TOP
    # 000042  JUMP_FORWARD 12 (to 68)
    # 000044  LOAD_CONST 2 (2)
    # 000046  COMPARE_OP 40 (==)
    # 000050  POP_JUMP_IF_FALSE 8 (to 68)
    # 000052  PUSH_NULL
    # 000054  LOAD_FAST 2 (log)
    # 000056  LOAD_FAST 3 (job)
    # 000058  CALL 1
    # 000066  POP_TOP
    # 000068  JUMP_BACKWARD 32 (to 6)
    # 000070  END_FOR
    # 000072  RETURN_CONST 0 (None)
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
    # FALLBACK code object 35; creation site recovered; body unavailable
    # match pattern stack operation is not modelled faithfully
    ...
    # CPython 3.12, first line 311; 80 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 33 (to 76)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 1 (run)
    # 000014  POP_JUMP_IF_TRUE 1 (to 18)
    # 000016  JUMP_BACKWARD 6 (to 6)
    # 000018  LOAD_FAST 3 (job)
    # 000020  COPY 1
    # 000022  LOAD_CONST 1 (1)
    # 000024  COMPARE_OP 40 (==)
    # 000028  POP_JUMP_IF_FALSE 10 (to 50)
    # 000030  POP_TOP
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST 1 (run)
    # 000036  LOAD_FAST 3 (job)
    # 000038  CALL 1
    # 000046  POP_TOP
    # 000048  JUMP_FORWARD 12 (to 74)
    # 000050  LOAD_CONST 2 (2)
    # 000052  COMPARE_OP 40 (==)
    # 000056  POP_JUMP_IF_FALSE 8 (to 74)
    # 000058  PUSH_NULL
    # 000060  LOAD_FAST 2 (log)
    # 000062  LOAD_FAST 3 (job)
    # 000064  CALL 1
    # 000072  POP_TOP
    # 000074  JUMP_BACKWARD 35 (to 6)
    # 000076  END_FOR
    # 000078  RETURN_CONST 0 (None)
def control_no_continue(jobs, run, log):
    for job in jobs:
        if not job:
            continue
        if log:
            continue
        try:
            run(job)
        except AttributeError:
            continue
        log(job)
def control_if(jobs, run, log):
    for job in jobs:
        if not job:
            continue
        if not log:
            continue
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
def except_body_continue(jobs, run, log):
    # FALLBACK code object 40; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 359; 68 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 11 (to 32)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  PUSH_NULL
    # 000016  LOAD_FAST 1 (run)
    # 000018  LOAD_FAST 3 (job)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  JUMP_BACKWARD 13 (to 6)
    # 000032  END_FOR
    # 000034  RETURN_CONST 0 (None)
    # 000036  PUSH_EXC_INFO
    # 000038  LOAD_GLOBAL 0 (KeyError)
    # 000048  CHECK_EXC_MATCH
    # 000050  POP_JUMP_IF_FALSE 3 (to 58)
    # 000052  POP_TOP
    # 000054  POP_EXCEPT
    # 000056  JUMP_FORWARD 4 (to 66)
    # 000058  RERAISE 0
    # 000060  COPY 3
    # 000062  POP_EXCEPT
    # 000064  RERAISE 1
    # 000066  JUMP_BACKWARD 31 (to 6)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 12 02 92 09 1e 05 9d 01 1e 05
def in_try(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
        except KeyError:
            continue
def in_with(jobs, run, log):
    # FALLBACK code object 42; creation site recovered; body unavailable
    # exception table differs from the recovered source protection stack (input 25/2/1, source none, node 9)
    ...
    # CPython 3.12, first line 379; 86 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 24 (to 58)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 2 (log)
    # 000014  BEFORE_WITH
    # 000016  POP_TOP
    # 000018  LOAD_FAST 3 (job)
    # 000020  POP_JUMP_IF_FALSE 8 (to 38)
    # 000022  PUSH_NULL
    # 000024  LOAD_FAST 1 (run)
    # 000026  LOAD_FAST 3 (job)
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
def in_handler(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            if job:
                log(job)
            continue
def in_finally(jobs, run, log):
    # FALLBACK code object 44; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.12, first line 397; 90 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 21 (to 52)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  PUSH_NULL
    # 000016  LOAD_FAST 1 (run)
    # 000018  LOAD_FAST 3 (job)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  LOAD_FAST 3 (job)
    # 000032  POP_JUMP_IF_FALSE 8 (to 50)
    # 000034  PUSH_NULL
    # 000036  LOAD_FAST 2 (log)
    # 000038  LOAD_FAST 3 (job)
    # 000040  CALL 1
    # 000048  POP_TOP
    # 000050  JUMP_BACKWARD 23 (to 6)
    # 000052  END_FOR
    # 000054  RETURN_CONST 0 (None)
    # 000056  PUSH_EXC_INFO
    # 000058  LOAD_FAST 3 (job)
    # 000060  POP_JUMP_IF_FALSE 8 (to 78)
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST 2 (log)
    # 000066  LOAD_FAST 3 (job)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  POP_TOP
    # 000080  POP_EXCEPT
    # 000082  JUMP_BACKWARD 39 (to 6)
    # 000084  COPY 3
    # 000086  POP_EXCEPT
    # 000088  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 08 1c 02 9c 0c 2a 05
def two_continues(jobs, run, log):
    for job in jobs:
        if job:
            if log:
                run(job)
            continue
        if run:
            log(job)
        continue
    return None
def async_for(jobs, run, log):
    async def inner():
        async for job in jobs:
            if job:
                run(job)
            continue
        return None
    return inner
def comp_if(jobs, run, log):
    for job in jobs:
        if [x for x in job if x]:
            run(job)
        continue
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
    # FALLBACK code object 51; creation site recovered; body unavailable
    # assertion shares a line-dependent optimized loop latch
    ...
    # CPython 3.12, first line 446; 26 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 6 (to 22)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  POP_JUMP_IF_TRUE 2 (to 20)
    # 000016  LOAD_ASSERTION_ERROR
    # 000018  RAISE_VARARGS 1
    # 000020  JUMP_BACKWARD 8 (to 6)
    # 000022  END_FOR
    # 000024  RETURN_CONST 0 (None)
