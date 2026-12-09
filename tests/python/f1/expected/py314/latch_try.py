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
    # CPython 3.14, first line 47; 56 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 12 (to 34)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST_BORROW 3 (job)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  JUMP_BACKWARD 14 (to 6)
    # 000034  END_FOR
    # 000036  POP_ITER
    # 000038  LOAD_CONST 0 (None)
    # 000040  RETURN_VALUE
    # 000042  PUSH_EXC_INFO
    # 000044  POP_TOP
    # 000046  POP_EXCEPT
    # 000048  JUMP_BACKWARD_NO_INTERRUPT 10 (to 30)
    # 000050  COPY 3
    # 000052  POP_EXCEPT
    # 000054  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 08 15 02 95 02 19 05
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
    # FALLBACK code object 19; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: terminal/stack layout
    ...
    # CPython 3.14, first line 176; 68 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 25 (to 60)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST_BORROW 3 (job)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_FALSE 15 (to 56)
    # 000026  NOT_TAKEN
    # 000028  LOAD_FAST_BORROW 1 (run)
    # 000030  TO_BOOL
    # 000038  POP_JUMP_IF_FALSE 4 (to 50)
    # 000042  NOT_TAKEN
    # 000044  POP_TOP
    # 000046  LOAD_SMALL_INT 1
    # 000048  RETURN_VALUE
    # 000050  POP_TOP
    # 000052  LOAD_SMALL_INT 2
    # 000054  RETURN_VALUE
    # 000056  JUMP_BACKWARD 27 (to 6)
    # 000060  END_FOR
    # 000062  POP_ITER
    # 000064  LOAD_CONST 1 (None)
    # 000066  RETURN_VALUE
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
    # CPython 3.14, first line 200; 78 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 12 (to 40)
    # 000016  NOT_TAKEN
    # 000018  NOP
    # 000020  LOAD_FAST_BORROW 1 (run)
    # 000022  PUSH_NULL
    # 000024  LOAD_FAST_BORROW 0 (jobs)
    # 000026  CALL 1
    # 000034  POP_TOP
    # 000036  JUMP_BACKWARD 19 (to 2)
    # 000040  LOAD_CONST 0 (None)
    # 000042  RETURN_VALUE
    # 000044  PUSH_EXC_INFO
    # 000046  LOAD_GLOBAL 0 (AttributeError)
    # 000056  CHECK_EXC_MATCH
    # 000058  POP_JUMP_IF_FALSE 4 (to 70)
    # 000062  NOT_TAKEN
    # 000064  POP_TOP
    # 000066  POP_EXCEPT
    # 000068  JUMP_BACKWARD_NO_INTERRUPT 17 (to 36)
    # 000070  RERAISE 0
    # 000072  COPY 3
    # 000074  POP_EXCEPT
    # 000076  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 8a 08 16 00 96 0b 24 03 a3 01 24 03
def while_if(jobs, run, log):
    while jobs:
        if run:
            log(jobs)
        continue
    return None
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
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.14, first line 291; 88 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 35 (to 80)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  COPY 1
    # 000016  LOAD_SMALL_INT 1
    # 000018  COMPARE_OP 88 (bool(==))
    # 000022  POP_JUMP_IF_FALSE 11 (to 48)
    # 000026  NOT_TAKEN
    # 000028  POP_TOP
    # 000030  LOAD_FAST_BORROW 1 (run)
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST_BORROW 3 (job)
    # 000036  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_FORWARD 14 (to 76)
    # 000048  LOAD_SMALL_INT 2
    # 000050  COMPARE_OP 88 (bool(==))
    # 000054  POP_JUMP_IF_FALSE 9 (to 76)
    # 000058  NOT_TAKEN
    # 000060  LOAD_FAST_BORROW 2 (log)
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST_BORROW 3 (job)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  JUMP_BACKWARD 37 (to 6)
    # 000080  END_FOR
    # 000082  POP_ITER
    # 000084  LOAD_CONST 1 (None)
    # 000086  RETURN_VALUE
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
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.14, first line 311; 108 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 45 (to 100)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST_BORROW 1 (run)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_TRUE 3 (to 32)
    # 000026  NOT_TAKEN
    # 000028  JUMP_BACKWARD 13 (to 6)
    # 000032  LOAD_FAST 3 (job)
    # 000034  COPY 1
    # 000036  LOAD_SMALL_INT 1
    # 000038  COMPARE_OP 88 (bool(==))
    # 000042  POP_JUMP_IF_FALSE 11 (to 68)
    # 000046  NOT_TAKEN
    # 000048  POP_TOP
    # 000050  LOAD_FAST_BORROW 1 (run)
    # 000052  PUSH_NULL
    # 000054  LOAD_FAST_BORROW 3 (job)
    # 000056  CALL 1
    # 000064  POP_TOP
    # 000066  JUMP_FORWARD 14 (to 96)
    # 000068  LOAD_SMALL_INT 2
    # 000070  COMPARE_OP 88 (bool(==))
    # 000074  POP_JUMP_IF_FALSE 9 (to 96)
    # 000078  NOT_TAKEN
    # 000080  LOAD_FAST_BORROW 2 (log)
    # 000082  PUSH_NULL
    # 000084  LOAD_FAST_BORROW 3 (job)
    # 000086  CALL 1
    # 000094  POP_TOP
    # 000096  JUMP_BACKWARD 47 (to 6)
    # 000100  END_FOR
    # 000102  POP_ITER
    # 000104  LOAD_CONST 1 (None)
    # 000106  RETURN_VALUE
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
        else:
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
    # CPython 3.14, first line 359; 80 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 12 (to 34)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST_BORROW 3 (job)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  JUMP_BACKWARD 14 (to 6)
    # 000034  END_FOR
    # 000036  POP_ITER
    # 000038  LOAD_CONST 0 (None)
    # 000040  RETURN_VALUE
    # 000042  PUSH_EXC_INFO
    # 000044  LOAD_GLOBAL 0 (KeyError)
    # 000054  CHECK_EXC_MATCH
    # 000056  POP_JUMP_IF_FALSE 4 (to 68)
    # 000060  NOT_TAKEN
    # 000062  POP_TOP
    # 000064  POP_EXCEPT
    # 000066  JUMP_FORWARD 4 (to 76)
    # 000068  RERAISE 0
    # 000070  COPY 3
    # 000072  POP_EXCEPT
    # 000074  RERAISE 1
    # 000076  JUMP_BACKWARD 37 (to 6)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 15 02 95 0b 23 05 a2 01 23 05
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
    # exception table differs from the recovered source protection stack (input 27/3/1, source none, node 9)
    ...
    # CPython 3.14, first line 379; 136 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 39 (to 88)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 2 (log)
    # 000014  COPY 1
    # 000016  LOAD_SPECIAL 1 (__exit__)
    # 000018  SWAP 2
    # 000020  SWAP 3
    # 000022  LOAD_SPECIAL 0 (__enter__)
    # 000024  CALL 0
    # 000032  POP_TOP
    # 000034  LOAD_FAST_BORROW 3 (job)
    # 000036  TO_BOOL
    # 000044  POP_JUMP_IF_FALSE 9 (to 66)
    # 000048  NOT_TAKEN
    # 000050  LOAD_FAST_BORROW 1 (run)
    # 000052  PUSH_NULL
    # 000054  LOAD_FAST_BORROW 3 (job)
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
    # CPython 3.14, first line 397; 122 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 28 (to 66)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST_BORROW 3 (job)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  LOAD_FAST_BORROW 3 (job)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_FALSE 9 (to 62)
    # 000044  NOT_TAKEN
    # 000046  LOAD_FAST_BORROW 2 (log)
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST_BORROW 3 (job)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  JUMP_BACKWARD 30 (to 6)
    # 000066  END_FOR
    # 000068  POP_ITER
    # 000070  LOAD_CONST 0 (None)
    # 000072  RETURN_VALUE
    # 000074  PUSH_EXC_INFO
    # 000076  LOAD_FAST 3 (job)
    # 000078  TO_BOOL
    # 000086  POP_JUMP_IF_FALSE 9 (to 108)
    # 000090  NOT_TAKEN
    # 000092  LOAD_FAST 2 (log)
    # 000094  PUSH_NULL
    # 000096  LOAD_FAST 3 (job)
    # 000098  CALL 1
    # 000106  POP_TOP
    # 000108  POP_TOP
    # 000110  POP_EXCEPT
    # 000112  JUMP_BACKWARD 55 (to 6)
    # 000116  COPY 3
    # 000118  POP_EXCEPT
    # 000120  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 08 25 02 a5 12 3a 05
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
    # CPython 3.14, first line 446; 44 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 13 (to 36)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST_BORROW 3 (job)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_TRUE 3 (to 32)
    # 000026  NOT_TAKEN
    # 000028  LOAD_COMMON_CONSTANT 0 (AssertionError)
    # 000030  RAISE_VARARGS 1
    # 000032  JUMP_BACKWARD 15 (to 6)
    # 000036  END_FOR
    # 000038  POP_ITER
    # 000040  LOAD_CONST 0 (None)
    # 000042  RETURN_VALUE
