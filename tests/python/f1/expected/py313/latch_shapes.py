# INCOMPLETE Python module; marked fallback bodies are not recovered source
def with_x(jobs, run, log):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # exception table differs from the recovered source protection stack (input 27/2/1, source none, node 9)
    ...
    # CPython 3.13, first line 7; 112 code bytes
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
def with_y(jobs, run, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # exception table differs from the recovered source protection stack (input none, source 27/2/1, node 0)
    ...
    # CPython 3.13, first line 15; 110 code bytes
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
    # 000102  JUMP_BACKWARD_NO_INTERRUPT 19 (to 66)
    # 000104  COPY 3
    # 000106  POP_EXCEPT
    # 000108  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 88 10 26 05 a6 0a 34 09
def with_z(jobs, run, log):
    for job in jobs:
        with log:
            if job:
                run(job)
def with_only_continue(jobs, run, log):
    for job in jobs:
        with log:
            continue
def with_call_continue(jobs, run, log):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # exception table differs from the recovered source protection stack (input 24/2/1, source none, node 9)
    ...
    # CPython 3.13, first line 37; 98 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 23 (to 56)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 2 (log)
    # 000014  BEFORE_WITH
    # 000016  POP_TOP
    # 000018  LOAD_FAST 1 (run)
    # 000020  PUSH_NULL
    # 000022  LOAD_FAST 3 (job)
    # 000024  CALL 1
    # 000032  POP_TOP
    # 000034  NOP
    # 000036  LOAD_CONST 0 (None)
    # 000038  LOAD_CONST 0 (None)
    # 000040  LOAD_CONST 0 (None)
    # 000042  CALL 2
    # 000050  POP_TOP
    # 000052  JUMP_BACKWARD 25 (to 6)
    # 000056  END_FOR
    # 000058  POP_TOP
    # 000060  RETURN_CONST 0 (None)
    # 000062  PUSH_EXC_INFO
    # 000064  WITH_EXCEPT_START
    # 000066  TO_BOOL
    # 000074  POP_JUMP_IF_TRUE 1 (to 80)
    # 000078  RERAISE 2
    # 000080  POP_TOP
    # 000082  POP_EXCEPT
    # 000084  POP_TOP
    # 000086  POP_TOP
    # 000088  JUMP_BACKWARD 43 (to 6)
    # 000092  COPY 3
    # 000094  POP_EXCEPT
    # 000096  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 88 0a 1f 05 9f 0a 2e 09
def with_call_after(jobs, run, log):
    for job in jobs:
        with log:
            run(job)
        continue
def with_as_after(jobs, run, log):
    for job in jobs:
        with log as held:
            run(held)
        continue
def with_two_after(jobs, run, log):
    for job in jobs:
        with log:
            with run:
                run(job)
        continue
def with_in_if_after(jobs, run, log):
    for job in jobs:
        if not job:
            continue
        with log:
            run(job)
        continue
def with_try_after(jobs, run, log):
    for job in jobs:
        with log:
            try:
                run(job)
            except KeyError:
                pass
        continue
def try_with_after(jobs, run, log):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.13, first line 83; 128 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 23 (to 56)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 2 (log)
    # 000016  BEFORE_WITH
    # 000018  POP_TOP
    # 000020  LOAD_FAST 1 (run)
    # 000022  PUSH_NULL
    # 000024  LOAD_FAST 3 (job)
    # 000026  CALL 1
    # 000034  POP_TOP
    # 000036  LOAD_CONST 0 (None)
    # 000038  LOAD_CONST 0 (None)
    # 000040  LOAD_CONST 0 (None)
    # 000042  CALL 2
    # 000050  POP_TOP
    # 000052  JUMP_BACKWARD 25 (to 6)
    # 000056  END_FOR
    # 000058  POP_TOP
    # 000060  RETURN_CONST 0 (None)
    # 000062  PUSH_EXC_INFO
    # 000064  WITH_EXCEPT_START
    # 000066  TO_BOOL
    # 000074  POP_JUMP_IF_TRUE 1 (to 80)
    # 000078  RERAISE 2
    # 000080  POP_TOP
    # 000082  POP_EXCEPT
    # 000084  POP_TOP
    # 000086  POP_TOP
    # 000088  JUMP_BACKWARD_NO_INTERRUPT 19 (to 52)
    # 000090  COPY 3
    # 000092  POP_EXCEPT
    # 000094  RERAISE 1
    # 000096  PUSH_EXC_INFO
    # 000098  LOAD_GLOBAL 0 (KeyError)
    # 000108  CHECK_EXC_MATCH
    # 000110  POP_JUMP_IF_FALSE 3 (to 120)
    # 000114  POP_TOP
    # 000116  POP_EXCEPT
    # 000118  JUMP_BACKWARD_NO_INTERRUPT 34 (to 52)
    # 000120  RERAISE 0
    # 000122  COPY 3
    # 000124  POP_EXCEPT
    # 000126  RERAISE 1
    # exception table: 32 encoded bytes (validated)
    # exception bytes +0: 87 02 30 02 89 09 1f 05 92 08 30 02 9f 0a 2d 09
    # exception bytes +16: a9 03 30 02 ad 03 30 02 b0 0a 3d 05 bc 01 3d 05
def with_mid(jobs, run, log):
    for job in jobs:
        if job:
            with log:
                run(job)
            continue
        log(job)
def while_plain(jobs, run, log):
    # FALLBACK code object 13; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.13, first line 102; 38 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 10 (to 36)
    # 000016  LOAD_FAST 1 (run)
    # 000018  PUSH_NULL
    # 000020  LOAD_FAST 0 (jobs)
    # 000022  CALL 1
    # 000030  POP_TOP
    # 000032  JUMP_BACKWARD 17 (to 2)
    # 000036  RETURN_CONST 0 (None)
def while_if_c(jobs, run, log):
    # FALLBACK code object 14; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.13, first line 108; 52 code bytes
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
def while_if_n(jobs, run, log):
    while jobs:
        if run:
            log(jobs)
def while_else_c(jobs, run, log):
    # FALLBACK code object 16; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.13, first line 121; 70 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 26 (to 68)
    # 000016  LOAD_FAST 1 (run)
    # 000018  TO_BOOL
    # 000026  POP_JUMP_IF_FALSE 9 (to 48)
    # 000030  LOAD_FAST 2 (log)
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST 0 (jobs)
    # 000036  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_FORWARD 8 (to 64)
    # 000048  LOAD_FAST 1 (run)
    # 000050  PUSH_NULL
    # 000052  LOAD_FAST 0 (jobs)
    # 000054  CALL 1
    # 000062  POP_TOP
    # 000064  JUMP_BACKWARD 33 (to 2)
    # 000068  RETURN_CONST 0 (None)
def while_try_c(jobs, run, log):
    # FALLBACK code object 17; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 130; 72 code bytes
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
    # 000042  LOAD_GLOBAL 0 (KeyError)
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
def while_try_n(jobs, run, log):
    while jobs:
        try:
            run(jobs)
        except KeyError:
            pass
def while_nested_c(jobs, run, log):
    # FALLBACK code object 19; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.13, first line 147; 70 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 27 (to 64)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_TRUE 2 (to 30)
    # 000026  JUMP_BACKWARD 12 (to 6)
    # 000030  LOAD_FAST 1 (run)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_FALSE 8 (to 60)
    # 000044  LOAD_FAST 2 (log)
    # 000046  PUSH_NULL
    # 000048  LOAD_FAST 3 (job)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  JUMP_BACKWARD 26 (to 12)
    # 000064  END_FOR
    # 000066  POP_TOP
    # 000068  RETURN_CONST 0 (None)
def while_and_c(jobs, run, log):
    # FALLBACK code object 20; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.13, first line 155; 68 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 25 (to 66)
    # 000016  LOAD_FAST 1 (run)
    # 000018  TO_BOOL
    # 000026  POP_JUMP_IF_FALSE 17 (to 64)
    # 000030  LOAD_FAST 2 (log)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_FALSE 8 (to 60)
    # 000044  LOAD_FAST 2 (log)
    # 000046  PUSH_NULL
    # 000048  LOAD_FAST 0 (jobs)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  JUMP_BACKWARD 31 (to 2)
    # 000064  RETURN_CONST 0 (None)
    # 000066  RETURN_CONST 0 (None)
def while_not_c(jobs, run, log):
    # FALLBACK code object 21; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.13, first line 162; 52 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_TRUE 17 (to 50)
    # 000016  LOAD_FAST 2 (log)
    # 000018  TO_BOOL
    # 000026  POP_JUMP_IF_FALSE 8 (to 46)
    # 000030  LOAD_FAST 2 (log)
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST 0 (jobs)
    # 000036  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_BACKWARD 24 (to 2)
    # 000050  RETURN_CONST 0 (None)
def while_cmp_c(jobs, run, log):
    # FALLBACK code object 22; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.13, first line 169; 48 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_LOAD_FAST 1 (jobs, run)
    # 000004  COMPARE_OP 18 (bool(<))
    # 000008  POP_JUMP_IF_FALSE 17 (to 46)
    # 000012  LOAD_FAST 2 (log)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_FALSE 8 (to 42)
    # 000026  LOAD_FAST 2 (log)
    # 000028  PUSH_NULL
    # 000030  LOAD_FAST 0 (jobs)
    # 000032  CALL 1
    # 000040  POP_TOP
    # 000042  JUMP_BACKWARD 22 (to 2)
    # 000046  RETURN_CONST 0 (None)
def while_true_break(jobs, run, log):
    while True:
        if run:
            return None
        continue
def while_true_try_else(jobs, run, log):
    while True:
        try:
            run(jobs)
        except KeyError:
            pass
        else:
            log(jobs)
        continue
def while_true_nested(jobs, run, log):
    # FALLBACK code object 25; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: for-body latch/exit
    ...
    # CPython 3.13, first line 194; 54 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 19 (to 48)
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
    # 000044  JUMP_BACKWARD 18 (to 12)
    # 000048  END_FOR
    # 000050  POP_TOP
    # 000052  RETURN_CONST 0 (None)
def while_one_if(jobs, run, log):
    while True:
        if run:
            log(jobs)
        continue
def for_in_while(jobs, run, log):
    # FALLBACK code object 27; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.13, first line 209; 70 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 26 (to 68)
    # 000016  LOAD_FAST 0 (jobs)
    # 000018  GET_ITER
    # 000020  FOR_ITER 18 (to 60)
    # 000024  STORE_FAST 3 (job)
    # 000026  LOAD_FAST 3 (job)
    # 000028  TO_BOOL
    # 000036  POP_JUMP_IF_FALSE 8 (to 56)
    # 000040  LOAD_FAST 1 (run)
    # 000042  PUSH_NULL
    # 000044  LOAD_FAST 3 (job)
    # 000046  CALL 1
    # 000054  POP_TOP
    # 000056  JUMP_BACKWARD 20 (to 20)
    # 000060  END_FOR
    # 000062  POP_TOP
    # 000064  JUMP_BACKWARD 33 (to 2)
    # 000068  RETURN_CONST 0 (None)
def match_case_c(jobs, run, log):
    for job in jobs:
        match job:
            case 1:
                run(job)
            case 2:
                log(job)
            case _:
                pass
        continue
    return None
def match_seq_c(jobs, run, log):
    for job in jobs:
        match job:
            case [a, b]:
                run(a)
            case _:
                log(job)
        continue
    return None
def try_else_only(jobs, run, log):
    # FALLBACK code object 30; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 240; 92 code bytes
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
    # 000054  POP_JUMP_IF_FALSE 11 (to 80)
    # 000058  POP_TOP
    # 000060  LOAD_FAST 2 (log)
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST 3 (job)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  POP_EXCEPT
    # 000078  JUMP_FORWARD 4 (to 88)
    # 000080  RERAISE 0
    # 000082  COPY 3
    # 000084  POP_EXCEPT
    # 000086  RERAISE 1
    # 000088  JUMP_BACKWARD 43 (to 6)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 14 02 94 12 29 05 a8 01 29 05
def try_handler_c(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            log(job)
            continue
        log(run)
def try_nested_c(jobs, run, log):
    for job in jobs:
        try:
            try:
                run(job)
            except KeyError:
                pass
        except ValueError:
            pass
        continue
def try_nested_inner_c(jobs, run, log):
    # FALLBACK code object 33; creation site recovered; body unavailable
    # exception table differs on a restored clause-end jump
    ...
    # CPython 3.13, first line 274; 108 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 13 (to 36)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  NOP
    # 000016  LOAD_FAST 1 (run)
    # 000018  PUSH_NULL
    # 000020  LOAD_FAST 3 (job)
    # 000022  CALL 1
    # 000030  POP_TOP
    # 000032  JUMP_BACKWARD 15 (to 6)
    # 000036  END_FOR
    # 000038  POP_TOP
    # 000040  RETURN_CONST 0 (None)
    # 000042  PUSH_EXC_INFO
    # 000044  LOAD_GLOBAL 0 (KeyError)
    # 000054  CHECK_EXC_MATCH
    # 000056  POP_JUMP_IF_FALSE 3 (to 66)
    # 000060  POP_TOP
    # 000062  POP_EXCEPT
    # 000064  JUMP_BACKWARD_NO_INTERRUPT 17 (to 32)
    # 000066  RERAISE 0
    # 000068  COPY 3
    # 000070  POP_EXCEPT
    # 000072  RERAISE 1
    # 000074  PUSH_EXC_INFO
    # 000076  LOAD_GLOBAL 2 (ValueError)
    # 000086  CHECK_EXC_MATCH
    # 000088  POP_JUMP_IF_FALSE 4 (to 100)
    # 000092  POP_TOP
    # 000094  POP_EXCEPT
    # 000096  JUMP_BACKWARD 47 (to 6)
    # 000100  RERAISE 0
    # 000102  COPY 3
    # 000104  POP_EXCEPT
    # 000106  RERAISE 1
    # exception table: 28 encoded bytes (validated)
    # exception bytes +0: 88 08 15 02 95 0a 22 05 9f 02 25 02 a1 01 22 05
    # exception bytes +16: a2 03 25 02 a5 0a 33 05 b2 01 33 05
def try_in_handler_c(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            try:
                log(job)
            except ValueError:
                pass
            continue
def try_in_else_c(jobs, run, log):
    # FALLBACK code object 35; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.13, first line 298; 124 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 21 (to 52)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 3 (job)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  NOP
    # 000032  LOAD_FAST 2 (log)
    # 000034  PUSH_NULL
    # 000036  LOAD_FAST 3 (job)
    # 000038  CALL 1
    # 000046  POP_TOP
    # 000048  JUMP_BACKWARD 23 (to 6)
    # 000052  END_FOR
    # 000054  POP_TOP
    # 000056  RETURN_CONST 0 (None)
    # 000058  PUSH_EXC_INFO
    # 000060  LOAD_GLOBAL 0 (ValueError)
    # 000070  CHECK_EXC_MATCH
    # 000072  POP_JUMP_IF_FALSE 3 (to 82)
    # 000076  POP_TOP
    # 000078  POP_EXCEPT
    # 000080  JUMP_BACKWARD_NO_INTERRUPT 17 (to 48)
    # 000082  RERAISE 0
    # 000084  COPY 3
    # 000086  POP_EXCEPT
    # 000088  RERAISE 1
    # 000090  PUSH_EXC_INFO
    # 000092  LOAD_GLOBAL 2 (KeyError)
    # 000102  CHECK_EXC_MATCH
    # 000104  POP_JUMP_IF_FALSE 4 (to 116)
    # 000108  POP_TOP
    # 000110  POP_EXCEPT
    # 000112  JUMP_BACKWARD 55 (to 6)
    # 000116  RERAISE 0
    # 000118  COPY 3
    # 000120  POP_EXCEPT
    # 000122  RERAISE 1
    # exception table: 24 encoded bytes (validated)
    # exception bytes +0: 87 08 2d 02 90 08 1d 02 9d 0a 2a 05 a9 01 2a 05
    # exception bytes +16: ad 0a 3b 05 ba 01 3b 05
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
def try_return_handler(jobs, run, log):
    # FALLBACK code object 37; creation site recovered; body unavailable
    # effectful continuation after restoring exception state is not factored
    ...
    # CPython 3.13, first line 324; 80 code bytes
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
    # 000054  POP_JUMP_IF_FALSE 7 (to 72)
    # 000058  POP_TOP
    # 000060  LOAD_FAST 3 (job)
    # 000062  SWAP 2
    # 000064  POP_EXCEPT
    # 000066  SWAP 2
    # 000068  POP_TOP
    # 000070  RETURN_VALUE
    # 000072  RERAISE 0
    # 000074  COPY 3
    # 000076  POP_EXCEPT
    # 000078  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 14 02 94 0c 25 05 a4 01 25 05
def try_raise_body(jobs, run, log):
    # FALLBACK code object 38; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 333; 60 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 4 (to 18)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 3 (job)
    # 000016  RAISE_VARARGS 1
    # 000018  END_FOR
    # 000020  POP_TOP
    # 000022  RETURN_CONST 0 (None)
    # 000024  PUSH_EXC_INFO
    # 000026  LOAD_GLOBAL 0 (KeyError)
    # 000036  CHECK_EXC_MATCH
    # 000038  POP_JUMP_IF_FALSE 3 (to 48)
    # 000042  POP_TOP
    # 000044  POP_EXCEPT
    # 000046  JUMP_FORWARD 4 (to 56)
    # 000048  RERAISE 0
    # 000050  COPY 3
    # 000052  POP_EXCEPT
    # 000054  RERAISE 1
    # 000056  JUMP_BACKWARD 27 (to 6)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 02 0c 02 8c 0a 19 05 98 01 19 05
def try_break_handler(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            return None
def try_loop_else(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            pass
        continue
    log(jobs)
def if_not(jobs, run, log):
    for job in jobs:
        if not job:
            run(job)
        continue
    return None
def if_is_none(jobs, run, log):
    for job in jobs:
        if job is None:
            run(job)
        continue
    return None
def if_chain(jobs, run, log):
    for job in jobs:
        if job:
            run(job)
        if log:
            log(job)
        continue
    return None
def if_deep(jobs, run, log):
    for job in jobs:
        if (job and run) and log:
            log(job)
        continue
    return None
def if_deep_inner(jobs, run, log):
    for job in jobs:
        if not job:
            continue
        if not run:
            continue
        if log:
            log(job)
        continue
    return None
def if_else_inner_c(jobs, run, log):
    for job in jobs:
        if job:
            run(job)
            continue
        if log:
            log(job)
        continue
    return None
def if_else_first_c(jobs, run, log):
    for job in jobs:
        if job:
            if log:
                log(job)
            continue
        run(job)
    return None
def if_walrus(jobs, run, log):
    for job in jobs:
        if (held := run(job)):
            log(held)
        continue
    return None
def assign_cond(jobs, run, log):
    for job in jobs:
        held = run if job else log
    return None
def for_tuple(jobs, run, log):
    for (a, b) in jobs:
        if a:
            run(b)
        continue
    return None
def for_enumerate(jobs, run, log):
    for (index, job) in enumerate(jobs):
        if index:
            run(job)
        continue
    return None
def gen_loop(jobs, run, log):
    for job in jobs:
        if job:
            (yield job)
        continue
    return None
async def async_loop(jobs, run, log):
    async for job in jobs:
        if job:
            await run(job)
        continue
    return None
async def async_with_after(jobs, run, log):
    for job in jobs:
        async with log:
            run(job)
        continue
async def async_try(jobs, run, log):
    # FALLBACK code object 55; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 471; 114 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  LOAD_FAST 0 (jobs)
    # 000008  GET_AITER
    # 000010  GET_ANEXT
    # 000012  LOAD_CONST 0 (None)
    # 000014  SEND 3 (to 24)
    # 000018  YIELD_VALUE 1
    # 000020  RESUME 3
    # 000022  JUMP_BACKWARD_NO_INTERRUPT 5 (to 14)
    # 000024  END_SEND
    # 000026  STORE_FAST 3 (job)
    # 000028  NOP
    # 000030  LOAD_FAST 1 (run)
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST 3 (job)
    # 000036  CALL 1
    # 000044  GET_AWAITABLE 0
    # 000046  LOAD_CONST 0 (None)
    # 000048  SEND 3 (to 58)
    # 000052  YIELD_VALUE 1
    # 000054  RESUME 3
    # 000056  JUMP_BACKWARD_NO_INTERRUPT 5 (to 48)
    # 000058  END_SEND
    # 000060  POP_TOP
    # 000062  JUMP_BACKWARD 28 (to 10)
    # 000066  CLEANUP_THROW
    # 000068  JUMP_BACKWARD_NO_INTERRUPT 23 (to 24)
    # 000070  CLEANUP_THROW
    # 000072  JUMP_BACKWARD_NO_INTERRUPT 8 (to 58)
    # 000074  PUSH_EXC_INFO
    # 000076  LOAD_GLOBAL 0 (KeyError)
    # 000086  CHECK_EXC_MATCH
    # 000088  POP_JUMP_IF_FALSE 3 (to 98)
    # 000092  POP_TOP
    # 000094  POP_EXCEPT
    # 000096  JUMP_BACKWARD_NO_INTERRUPT 18 (to 62)
    # 000098  RERAISE 0
    # 000100  COPY 3
    # 000102  POP_EXCEPT
    # 000104  RERAISE 1
    # 000106  END_ASYNC_FOR
    # 000108  RETURN_CONST 0 (None)
    # 000110  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000112  RERAISE 1
    # exception table: 60 encoded bytes (validated)
    # exception bytes +0: 82 03 37 01 85 04 35 02 89 01 21 06 8a 03 35 02
    # exception bytes +16: 8d 01 37 01 8f 0b 25 02 9a 01 23 06 9b 04 25 02
    # exception bytes +32: 9f 02 37 01 a1 01 35 02 a3 01 25 02 a5 0a 32 05
    # exception bytes +48: af 02 37 01 b1 01 32 05 b2 05 37 01
def lambda_body(jobs, run, log):
    for job in jobs:
        if job:
            run(lambda : job)
        continue
    return None
def del_last(jobs, run, log):
    for job in jobs:
        if job:
            del job
        continue
    return None
def return_arm(jobs, run, log):
    for job in jobs:
        if job:
            return job
        continue
    return None
def raise_arm(jobs, run, log):
    for job in jobs:
        if job:
            raise job
        continue
    return None
def break_arm(jobs, run, log):
    for job in jobs:
        if job:
            return None
        continue
    return None
def continue_arm(jobs, run, log):
    for job in jobs:
        if not job:
            continue
    return None
def only_continue(jobs, run, log):
    for job in jobs:
        pass
    return None
def call_continue(jobs, run, log):
    for job in jobs:
        run(job)
    return None
def module_like(jobs, run, log):
    for job in jobs:
        if job:
            import os
        continue
    return None
class Holder:
    for job in ():
        if job:
            job()
        continue
def try_in_if_after(jobs, run, log):
    # FALLBACK code object 67; creation site recovered; body unavailable
    # outside jump enters the exit jump of a recovered try
    ...
    # CPython 3.13, first line 547; 86 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 19 (to 48)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_FALSE 9 (to 44)
    # 000026  NOP
    # 000028  LOAD_FAST 1 (run)
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 3 (job)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  JUMP_BACKWARD 21 (to 6)
    # 000048  END_FOR
    # 000050  POP_TOP
    # 000052  RETURN_CONST 0 (None)
    # 000054  PUSH_EXC_INFO
    # 000056  LOAD_GLOBAL 0 (KeyError)
    # 000066  CHECK_EXC_MATCH
    # 000068  POP_JUMP_IF_FALSE 3 (to 78)
    # 000072  POP_TOP
    # 000074  POP_EXCEPT
    # 000076  JUMP_BACKWARD_NO_INTERRUPT 17 (to 44)
    # 000078  RERAISE 0
    # 000080  COPY 3
    # 000082  POP_EXCEPT
    # 000084  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 8e 08 1b 02 9b 0a 28 05 a7 01 28 05
def try_in_else_after(jobs, run, log):
    # FALLBACK code object 68; creation site recovered; body unavailable
    # outside jump enters the exit jump of a recovered try
    ...
    # CPython 3.13, first line 557; 104 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 28 (to 66)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_FALSE 9 (to 44)
    # 000026  LOAD_FAST 2 (log)
    # 000028  PUSH_NULL
    # 000030  LOAD_FAST 3 (job)
    # 000032  CALL 1
    # 000040  POP_TOP
    # 000042  JUMP_FORWARD 9 (to 62)
    # 000044  NOP
    # 000046  LOAD_FAST 1 (run)
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST 3 (job)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  JUMP_BACKWARD 30 (to 6)
    # 000066  END_FOR
    # 000068  POP_TOP
    # 000070  RETURN_CONST 0 (None)
    # 000072  PUSH_EXC_INFO
    # 000074  LOAD_GLOBAL 0 (KeyError)
    # 000084  CHECK_EXC_MATCH
    # 000086  POP_JUMP_IF_FALSE 3 (to 96)
    # 000090  POP_TOP
    # 000092  POP_EXCEPT
    # 000094  JUMP_BACKWARD_NO_INTERRUPT 17 (to 62)
    # 000096  RERAISE 0
    # 000098  COPY 3
    # 000100  POP_EXCEPT
    # 000102  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 97 08 24 02 a4 0a 31 05 b0 01 31 05
def try_in_with_after(jobs, run, log):
    for job in jobs:
        with log:
            try:
                run(job)
            except KeyError:
                pass
        continue
def try_in_loop_after(jobs, run, log):
    for job in jobs:
        for part in job:
            try:
                run(part)
            except KeyError:
                continue
def break_in_try_after(jobs, run, log):
    for job in jobs:
        for part in job:
            if not part:
                continue
            break
        try:
            run(job)
        except KeyError:
            pass
        continue
def with_no_continue_try(jobs, run, log):
    for job in jobs:
        with log:
            run(job)
def loop_break_no_continue(jobs, run, log):
    # FALLBACK code object 73; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.13, first line 607; 60 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 22 (to 54)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  GET_ITER
    # 000016  FOR_ITER 13 (to 46)
    # 000020  STORE_FAST 4 (part)
    # 000022  LOAD_FAST 4 (part)
    # 000024  TO_BOOL
    # 000032  POP_JUMP_IF_TRUE 2 (to 40)
    # 000036  JUMP_BACKWARD 12 (to 16)
    # 000040  POP_TOP
    # 000042  JUMP_BACKWARD 20 (to 6)
    # 000046  END_FOR
    # 000048  POP_TOP
    # 000050  JUMP_BACKWARD 24 (to 6)
    # 000054  END_FOR
    # 000056  POP_TOP
    # 000058  RETURN_CONST 0 (None)
def match_no_continue(jobs, run, log):
    # FALLBACK code object 74; creation site recovered; body unavailable
    # match pattern leaves unconsumed pattern values
    ...
    # CPython 3.13, first line 614; 88 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 36 (to 82)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  COPY 1
    # 000016  LOAD_CONST 1 (1)
    # 000018  COMPARE_OP 88 (bool(==))
    # 000022  POP_JUMP_IF_FALSE 11 (to 48)
    # 000026  POP_TOP
    # 000028  LOAD_FAST 1 (run)
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 3 (job)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  JUMP_BACKWARD 21 (to 6)
    # 000048  LOAD_CONST 2 (2)
    # 000050  COMPARE_OP 88 (bool(==))
    # 000054  POP_JUMP_IF_TRUE 2 (to 62)
    # 000058  JUMP_BACKWARD 28 (to 6)
    # 000062  LOAD_FAST 2 (log)
    # 000064  PUSH_NULL
    # 000066  LOAD_FAST 3 (job)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  JUMP_BACKWARD 38 (to 6)
    # 000082  END_FOR
    # 000084  POP_TOP
    # 000086  RETURN_CONST 0 (None)
def try_no_continue(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            continue
def elif_no_continue(jobs, run, log):
    for job in jobs:
        if job:
            run(job)
            continue
        if log:
            log(job)
            continue
        run(log)
    return None
