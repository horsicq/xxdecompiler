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
    # CPython 3.13, first line 47; 54 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 12 (to 34)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 3 (job)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  JUMP_BACKWARD 14 (to 6)
    # 000034  END_FOR
    # 000036  POP_TOP
    # 000038  RETURN_CONST 0 (None)
    # 000040  PUSH_EXC_INFO
    # 000042  POP_TOP
    # 000044  POP_EXCEPT
    # 000046  JUMP_BACKWARD_NO_INTERRUPT 9 (to 30)
    # 000048  COPY 3
    # 000050  POP_EXCEPT
    # 000052  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 08 14 02 94 02 18 05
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
    # CPython 3.13, first line 200; 72 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 11 (to 38)
    # 000016  NOP
    # 000018  LOAD_FAST 1 (run)
    # 000020  PUSH_NULL
    # 000022  LOAD_FAST 0 (jobs)
    # 000024  CALL 1
    # 000032  POP_TOP
    # 000034  JUMP_BACKWARD 18 (to 2)
    # 000038  RETURN_CONST 0 (None)
    # 000040  PUSH_EXC_INFO
    # 000042  LOAD_GLOBAL 0 (AttributeError)
    # 000052  CHECK_EXC_MATCH
    # 000054  POP_JUMP_IF_FALSE 3 (to 64)
    # 000058  POP_TOP
    # 000060  POP_EXCEPT
    # 000062  JUMP_BACKWARD_NO_INTERRUPT 15 (to 34)
    # 000064  RERAISE 0
    # 000066  COPY 3
    # 000068  POP_EXCEPT
    # 000070  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 89 08 14 00 94 0a 21 03 a0 01 21 03
def while_if(jobs, run, log):
    # FALLBACK code object 23; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.13, first line 209; 52 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 17 (to 50)
    # 000016  LOAD_FAST 1 (run)
    # 000018  TO_BOOL
    # 000026  POP_JUMP_IF_FALSE 8 (to 46)
    # 000030  LOAD_FAST 2 (log)
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST 0 (jobs)
    # 000036  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_BACKWARD 24 (to 2)
    # 000050  RETURN_CONST 0 (None)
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
    # CPython 3.13, first line 291; 82 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 33 (to 76)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  COPY 1
    # 000016  LOAD_CONST 1 (1)
    # 000018  COMPARE_OP 88 (bool(==))
    # 000022  POP_JUMP_IF_FALSE 10 (to 46)
    # 000026  POP_TOP
    # 000028  LOAD_FAST 1 (run)
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 3 (job)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  JUMP_FORWARD 13 (to 72)
    # 000046  LOAD_CONST 2 (2)
    # 000048  COMPARE_OP 88 (bool(==))
    # 000052  POP_JUMP_IF_FALSE 8 (to 72)
    # 000056  LOAD_FAST 2 (log)
    # 000058  PUSH_NULL
    # 000060  LOAD_FAST 3 (job)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  JUMP_BACKWARD 35 (to 6)
    # 000076  END_FOR
    # 000078  POP_TOP
    # 000080  RETURN_CONST 0 (None)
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
    # CPython 3.13, first line 311; 100 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 42 (to 94)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 1 (run)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_TRUE 2 (to 30)
    # 000026  JUMP_BACKWARD 12 (to 6)
    # 000030  LOAD_FAST 3 (job)
    # 000032  COPY 1
    # 000034  LOAD_CONST 1 (1)
    # 000036  COMPARE_OP 88 (bool(==))
    # 000040  POP_JUMP_IF_FALSE 10 (to 64)
    # 000044  POP_TOP
    # 000046  LOAD_FAST 1 (run)
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST 3 (job)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  JUMP_FORWARD 13 (to 90)
    # 000064  LOAD_CONST 2 (2)
    # 000066  COMPARE_OP 88 (bool(==))
    # 000070  POP_JUMP_IF_FALSE 8 (to 90)
    # 000074  LOAD_FAST 2 (log)
    # 000076  PUSH_NULL
    # 000078  LOAD_FAST 3 (job)
    # 000080  CALL 1
    # 000088  POP_TOP
    # 000090  JUMP_BACKWARD 44 (to 6)
    # 000094  END_FOR
    # 000096  POP_TOP
    # 000098  RETURN_CONST 0 (None)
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
    # CPython 3.13, first line 359; 76 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 12 (to 34)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 3 (job)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  JUMP_BACKWARD 14 (to 6)
    # 000034  END_FOR
    # 000036  POP_TOP
    # 000038  RETURN_CONST 0 (None)
    # 000040  PUSH_EXC_INFO
    # 000042  LOAD_GLOBAL 0 (KeyError)
    # 000052  CHECK_EXC_MATCH
    # 000054  POP_JUMP_IF_FALSE 3 (to 64)
    # 000058  POP_TOP
    # 000060  POP_EXCEPT
    # 000062  JUMP_FORWARD 4 (to 72)
    # 000064  RERAISE 0
    # 000066  COPY 3
    # 000068  POP_EXCEPT
    # 000070  RERAISE 1
    # 000072  JUMP_BACKWARD 35 (to 6)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 14 02 94 0a 21 05 a0 01 21 05
def in_try(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
        except KeyError:
            continue
        continue
def in_with(jobs, run, log):
    # FALLBACK code object 42; creation site recovered; body unavailable
    # exception table differs from the recovered source protection stack (input 27/2/1, source none, node 9)
    ...
    # CPython 3.13, first line 379; 112 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 30 (to 70)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 2 (log)
    # 000014  BEFORE_WITH
    # 000016  POP_TOP
    # 000018  LOAD_FAST 3 (job)
    # 000020  TO_BOOL
    # 000028  POP_JUMP_IF_FALSE 8 (to 48)
    # 000032  LOAD_FAST 1 (run)
    # 000034  PUSH_NULL
    # 000036  LOAD_FAST 3 (job)
    # 000038  CALL 1
    # 000046  POP_TOP
    # 000048  NOP
    # 000050  LOAD_CONST 0 (None)
    # 000052  LOAD_CONST 0 (None)
    # 000054  LOAD_CONST 0 (None)
    # 000056  CALL 2
    # 000064  POP_TOP
    # 000066  JUMP_BACKWARD 32 (to 6)
    # 000070  END_FOR
    # 000072  POP_TOP
    # 000074  RETURN_CONST 0 (None)
    # 000076  PUSH_EXC_INFO
    # 000078  WITH_EXCEPT_START
    # 000080  TO_BOOL
    # 000088  POP_JUMP_IF_TRUE 1 (to 94)
    # 000092  RERAISE 2
    # 000094  POP_TOP
    # 000096  POP_EXCEPT
    # 000098  POP_TOP
    # 000100  POP_TOP
    # 000102  JUMP_BACKWARD 50 (to 6)
    # 000106  COPY 3
    # 000108  POP_EXCEPT
    # 000110  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 88 11 26 05 a6 0a 35 09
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
    # CPython 3.13, first line 397; 116 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 27 (to 64)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 3 (job)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  LOAD_FAST 3 (job)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_FALSE 8 (to 60)
    # 000044  LOAD_FAST 2 (log)
    # 000046  PUSH_NULL
    # 000048  LOAD_FAST 3 (job)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  JUMP_BACKWARD 29 (to 6)
    # 000064  END_FOR
    # 000066  POP_TOP
    # 000068  RETURN_CONST 0 (None)
    # 000070  PUSH_EXC_INFO
    # 000072  LOAD_FAST 3 (job)
    # 000074  TO_BOOL
    # 000082  POP_JUMP_IF_FALSE 8 (to 102)
    # 000086  LOAD_FAST 2 (log)
    # 000088  PUSH_NULL
    # 000090  LOAD_FAST 3 (job)
    # 000092  CALL 1
    # 000100  POP_TOP
    # 000102  POP_TOP
    # 000104  POP_EXCEPT
    # 000106  JUMP_BACKWARD 52 (to 6)
    # 000110  COPY 3
    # 000112  POP_EXCEPT
    # 000114  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 08 23 02 a3 11 37 05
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
    # CPython 3.13, first line 446; 40 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 12 (to 34)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_TRUE 2 (to 30)
    # 000026  LOAD_ASSERTION_ERROR
    # 000028  RAISE_VARARGS 1
    # 000030  JUMP_BACKWARD 14 (to 6)
    # 000034  END_FOR
    # 000036  POP_TOP
    # 000038  RETURN_CONST 0 (None)
