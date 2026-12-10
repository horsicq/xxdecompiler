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
    for job in jobs:
        try:
            run(job)
        except:
            pass
        continue
def try_in_if(jobs, run, log):
    for job in jobs:
        if job:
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
    # CPython 3.11, first line 200; 70 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 30 (to 66)
    # 000006  NOP
    # 000008  PUSH_NULL
    # 000010  LOAD_FAST 1 (run)
    # 000012  LOAD_FAST 0 (jobs)
    # 000014  PRECALL 1
    # 000018  CALL 1
    # 000028  POP_TOP
    # 000030  JUMP_FORWARD 16 (to 64)
    # 000032  PUSH_EXC_INFO
    # 000034  LOAD_GLOBAL 0 (AttributeError)
    # 000046  CHECK_EXC_MATCH
    # 000048  POP_JUMP_FORWARD_IF_FALSE 3 (to 56)
    # 000050  POP_TOP
    # 000052  POP_EXCEPT
    # 000054  JUMP_FORWARD 4 (to 64)
    # 000056  RERAISE 0
    # 000058  COPY 3
    # 000060  POP_EXCEPT
    # 000062  RERAISE 1
    # 000064  JUMP_BACKWARD 32 (to 2)
    # 000066  LOAD_CONST 0 (None)
    # 000068  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 84 0b 10 00 90 0a 1d 03 9c 01 1d 03
def while_if(jobs, run, log):
    # FALLBACK code object 23; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.11, first line 209; 38 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 14 (to 34)
    # 000006  LOAD_FAST 1 (run)
    # 000008  POP_JUMP_FORWARD_IF_FALSE 11 (to 32)
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 2 (log)
    # 000014  LOAD_FAST 0 (jobs)
    # 000016  PRECALL 1
    # 000020  CALL 1
    # 000030  POP_TOP
    # 000032  JUMP_BACKWARD 16 (to 2)
    # 000034  LOAD_CONST 0 (None)
    # 000036  RETURN_VALUE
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
            if part:
                break
    return None
def match_plain(jobs, run, log):
    # FALLBACK code object 33; creation site recovered; body unavailable
    # match pattern stack operation is not modelled faithfully
    ...
    # CPython 3.11, first line 291; 88 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 38 (to 84)
    # 000008  STORE_FAST 3 (job)
    # 000010  LOAD_FAST 3 (job)
    # 000012  COPY 1
    # 000014  LOAD_CONST 1 (1)
    # 000016  COMPARE_OP 2 (==)
    # 000022  POP_JUMP_FORWARD_IF_FALSE 13 (to 50)
    # 000024  POP_TOP
    # 000026  PUSH_NULL
    # 000028  LOAD_FAST 1 (run)
    # 000030  LOAD_FAST 3 (job)
    # 000032  PRECALL 1
    # 000036  CALL 1
    # 000046  POP_TOP
    # 000048  JUMP_FORWARD 16 (to 82)
    # 000050  LOAD_CONST 2 (2)
    # 000052  COMPARE_OP 2 (==)
    # 000058  POP_JUMP_FORWARD_IF_FALSE 11 (to 82)
    # 000060  PUSH_NULL
    # 000062  LOAD_FAST 2 (log)
    # 000064  LOAD_FAST 3 (job)
    # 000066  PRECALL 1
    # 000070  CALL 1
    # 000080  POP_TOP
    # 000082  JUMP_BACKWARD 39 (to 6)
    # 000084  LOAD_CONST 0 (None)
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
    # match pattern stack operation is not modelled faithfully
    ...
    # CPython 3.11, first line 311; 94 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 41 (to 90)
    # 000008  STORE_FAST 3 (job)
    # 000010  LOAD_FAST 1 (run)
    # 000012  POP_JUMP_FORWARD_IF_FALSE 37 (to 88)
    # 000014  LOAD_FAST 3 (job)
    # 000016  COPY 1
    # 000018  LOAD_CONST 1 (1)
    # 000020  COMPARE_OP 2 (==)
    # 000026  POP_JUMP_FORWARD_IF_FALSE 13 (to 54)
    # 000028  POP_TOP
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 1 (run)
    # 000034  LOAD_FAST 3 (job)
    # 000036  PRECALL 1
    # 000040  CALL 1
    # 000050  POP_TOP
    # 000052  JUMP_FORWARD 16 (to 86)
    # 000054  LOAD_CONST 2 (2)
    # 000056  COMPARE_OP 2 (==)
    # 000062  POP_JUMP_FORWARD_IF_FALSE 11 (to 86)
    # 000064  PUSH_NULL
    # 000066  LOAD_FAST 2 (log)
    # 000068  LOAD_FAST 3 (job)
    # 000070  PRECALL 1
    # 000074  CALL 1
    # 000084  POP_TOP
    # 000086  JUMP_BACKWARD 41 (to 6)
    # 000088  JUMP_BACKWARD 42 (to 6)
    # 000090  LOAD_CONST 0 (None)
    # 000092  RETURN_VALUE
def control_no_continue(jobs, run, log):
    # FALLBACK code object 36; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 322; 104 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 46 (to 100)
    # 000008  STORE_FAST 3 (job)
    # 000010  LOAD_FAST 3 (job)
    # 000012  POP_JUMP_FORWARD_IF_FALSE 42 (to 98)
    # 000014  LOAD_FAST 2 (log)
    # 000016  POP_JUMP_FORWARD_IF_TRUE 40 (to 98)
    # 000018  NOP
    # 000020  PUSH_NULL
    # 000022  LOAD_FAST 1 (run)
    # 000024  LOAD_FAST 3 (job)
    # 000026  PRECALL 1
    # 000030  CALL 1
    # 000040  POP_TOP
    # 000042  PUSH_NULL
    # 000044  LOAD_FAST 2 (log)
    # 000046  LOAD_FAST 3 (job)
    # 000048  PRECALL 1
    # 000052  CALL 1
    # 000062  POP_TOP
    # 000064  JUMP_BACKWARD 30 (to 6)
    # 000066  PUSH_EXC_INFO
    # 000068  LOAD_GLOBAL 0 (AttributeError)
    # 000080  CHECK_EXC_MATCH
    # 000082  POP_JUMP_FORWARD_IF_FALSE 3 (to 90)
    # 000084  POP_TOP
    # 000086  POP_EXCEPT
    # 000088  JUMP_BACKWARD 42 (to 6)
    # 000090  RERAISE 0
    # 000092  COPY 3
    # 000094  POP_EXCEPT
    # 000096  RERAISE 1
    # 000098  JUMP_BACKWARD 47 (to 6)
    # 000100  LOAD_CONST 0 (None)
    # 000102  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 8a 0b 21 02 a1 0a 2e 05 ad 01 2e 05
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
def except_body_continue(jobs, run, log):
    for job in jobs:
        try:
            run(job)
            continue
        except KeyError:
            pass
        continue
def in_try(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
            continue
        except KeyError:
            continue
def in_with(jobs, run, log):
    # FALLBACK code object 42; creation site recovered; body unavailable
    # manager marker and following continue have different compiler cleanup jumps
    ...
    # CPython 3.11, first line 379; 96 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 42 (to 92)
    # 000008  STORE_FAST 3 (job)
    # 000010  LOAD_FAST 2 (log)
    # 000012  BEFORE_WITH
    # 000014  POP_TOP
    # 000016  LOAD_FAST 3 (job)
    # 000018  POP_JUMP_FORWARD_IF_FALSE 11 (to 42)
    # 000020  PUSH_NULL
    # 000022  LOAD_FAST 1 (run)
    # 000024  LOAD_FAST 3 (job)
    # 000026  PRECALL 1
    # 000030  CALL 1
    # 000040  POP_TOP
    # 000042  NOP
    # 000044  LOAD_CONST 0 (None)
    # 000046  LOAD_CONST 0 (None)
    # 000048  LOAD_CONST 0 (None)
    # 000050  PRECALL 2
    # 000054  CALL 2
    # 000064  POP_TOP
    # 000066  JUMP_BACKWARD 31 (to 6)
    # 000068  PUSH_EXC_INFO
    # 000070  WITH_EXCEPT_START
    # 000072  POP_JUMP_FORWARD_IF_TRUE 4 (to 82)
    # 000074  RERAISE 2
    # 000076  COPY 3
    # 000078  POP_EXCEPT
    # 000080  RERAISE 1
    # 000082  POP_TOP
    # 000084  POP_EXCEPT
    # 000086  POP_TOP
    # 000088  POP_TOP
    # 000090  JUMP_BACKWARD 43 (to 6)
    # 000092  LOAD_CONST 0 (None)
    # 000094  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 0f 22 05 a2 04 26 09 a9 01 26 09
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
    # CPython 3.11, first line 397; 106 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 47 (to 102)
    # 000008  STORE_FAST 3 (job)
    # 000010  NOP
    # 000012  PUSH_NULL
    # 000014  LOAD_FAST 1 (run)
    # 000016  LOAD_FAST 3 (job)
    # 000018  PRECALL 1
    # 000022  CALL 1
    # 000032  POP_TOP
    # 000034  LOAD_FAST 3 (job)
    # 000036  POP_JUMP_FORWARD_IF_FALSE 11 (to 60)
    # 000038  PUSH_NULL
    # 000040  LOAD_FAST 2 (log)
    # 000042  LOAD_FAST 3 (job)
    # 000044  PRECALL 1
    # 000048  CALL 1
    # 000058  POP_TOP
    # 000060  JUMP_BACKWARD 28 (to 6)
    # 000062  PUSH_EXC_INFO
    # 000064  LOAD_FAST 3 (job)
    # 000066  POP_JUMP_FORWARD_IF_FALSE 11 (to 90)
    # 000068  PUSH_NULL
    # 000070  LOAD_FAST 2 (log)
    # 000072  LOAD_FAST 3 (job)
    # 000074  PRECALL 1
    # 000078  CALL 1
    # 000088  POP_TOP
    # 000090  POP_TOP
    # 000092  POP_EXCEPT
    # 000094  JUMP_BACKWARD 45 (to 6)
    # 000096  COPY 3
    # 000098  POP_EXCEPT
    # 000100  RERAISE 1
    # 000102  LOAD_CONST 0 (None)
    # 000104  RETURN_VALUE
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 86 0b 1f 02 9f 0f 30 05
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
    for job in jobs:
        assert job
    return None
