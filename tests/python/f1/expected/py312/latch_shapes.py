# INCOMPLETE Python module; marked fallback bodies are not recovered source
def with_x(jobs, run, log):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # exception table differs from the recovered source protection stack (input 25/2/1, source none, node 9)
    ...
    # CPython 3.12, first line 7; 86 code bytes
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
def with_y(jobs, run, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # exception table differs from the recovered source protection stack (input none, source 25/2/1, node 0)
    ...
    # CPython 3.12, first line 15; 86 code bytes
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
    # 000078  JUMP_BACKWARD 12 (to 56)
    # 000080  COPY 3
    # 000082  POP_EXCEPT
    # 000084  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 88 0b 1f 05 9f 05 28 09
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
    # exception table differs from the recovered source protection stack (input 23/2/1, source none, node 9)
    ...
    # CPython 3.12, first line 37; 82 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 22 (to 54)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 2 (log)
    # 000014  BEFORE_WITH
    # 000016  POP_TOP
    # 000018  PUSH_NULL
    # 000020  LOAD_FAST 1 (run)
    # 000022  LOAD_FAST 3 (job)
    # 000024  CALL 1
    # 000032  POP_TOP
    # 000034  NOP
    # 000036  LOAD_CONST 0 (None)
    # 000038  LOAD_CONST 0 (None)
    # 000040  LOAD_CONST 0 (None)
    # 000042  CALL 2
    # 000050  POP_TOP
    # 000052  JUMP_BACKWARD 24 (to 6)
    # 000054  END_FOR
    # 000056  RETURN_CONST 0 (None)
    # 000058  PUSH_EXC_INFO
    # 000060  WITH_EXCEPT_START
    # 000062  POP_JUMP_IF_TRUE 1 (to 66)
    # 000064  RERAISE 2
    # 000066  POP_TOP
    # 000068  POP_EXCEPT
    # 000070  POP_TOP
    # 000072  POP_TOP
    # 000074  JUMP_BACKWARD 35 (to 6)
    # 000076  COPY 3
    # 000078  POP_EXCEPT
    # 000080  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 88 0a 1d 05 9d 05 26 09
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
    # CPython 3.12, first line 83; 112 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 22 (to 54)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 2 (log)
    # 000016  BEFORE_WITH
    # 000018  POP_TOP
    # 000020  PUSH_NULL
    # 000022  LOAD_FAST 1 (run)
    # 000024  LOAD_FAST 3 (job)
    # 000026  CALL 1
    # 000034  POP_TOP
    # 000036  LOAD_CONST 0 (None)
    # 000038  LOAD_CONST 0 (None)
    # 000040  LOAD_CONST 0 (None)
    # 000042  CALL 2
    # 000050  POP_TOP
    # 000052  JUMP_BACKWARD 24 (to 6)
    # 000054  END_FOR
    # 000056  RETURN_CONST 0 (None)
    # 000058  PUSH_EXC_INFO
    # 000060  WITH_EXCEPT_START
    # 000062  POP_JUMP_IF_TRUE 1 (to 66)
    # 000064  RERAISE 2
    # 000066  POP_TOP
    # 000068  POP_EXCEPT
    # 000070  POP_TOP
    # 000072  POP_TOP
    # 000074  JUMP_BACKWARD 12 (to 52)
    # 000076  COPY 3
    # 000078  POP_EXCEPT
    # 000080  RERAISE 1
    # 000082  PUSH_EXC_INFO
    # 000084  LOAD_GLOBAL 0 (KeyError)
    # 000094  CHECK_EXC_MATCH
    # 000096  POP_JUMP_IF_FALSE 3 (to 104)
    # 000098  POP_TOP
    # 000100  POP_EXCEPT
    # 000102  JUMP_BACKWARD 26 (to 52)
    # 000104  RERAISE 0
    # 000106  COPY 3
    # 000108  POP_EXCEPT
    # 000110  RERAISE 1
    # exception table: 28 encoded bytes (validated)
    # exception bytes +0: 87 02 29 02 89 09 1d 05 92 08 29 02 9d 05 26 09
    # exception bytes +16: a2 07 29 02 a9 09 35 05 b4 01 35 05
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
    # CPython 3.12, first line 102; 26 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_IF_FALSE 9 (to 24)
    # 000006  PUSH_NULL
    # 000008  LOAD_FAST 1 (run)
    # 000010  LOAD_FAST 0 (jobs)
    # 000012  CALL 1
    # 000020  POP_TOP
    # 000022  JUMP_BACKWARD 11 (to 2)
    # 000024  RETURN_CONST 0 (None)
def while_if_c(jobs, run, log):
    # FALLBACK code object 14; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.12, first line 108; 30 code bytes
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
def while_if_n(jobs, run, log):
    while jobs:
        if run:
            log(jobs)
def while_else_c(jobs, run, log):
    # FALLBACK code object 16; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.12, first line 121; 48 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_IF_FALSE 20 (to 46)
    # 000006  LOAD_FAST 1 (run)
    # 000008  POP_JUMP_IF_FALSE 9 (to 28)
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 2 (log)
    # 000014  LOAD_FAST 0 (jobs)
    # 000016  CALL 1
    # 000024  POP_TOP
    # 000026  JUMP_FORWARD 8 (to 44)
    # 000028  PUSH_NULL
    # 000030  LOAD_FAST 1 (run)
    # 000032  LOAD_FAST 0 (jobs)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  JUMP_BACKWARD 22 (to 2)
    # 000046  RETURN_CONST 0 (None)
def while_try_c(jobs, run, log):
    # FALLBACK code object 17; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 130; 58 code bytes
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
    # 000030  LOAD_GLOBAL 0 (KeyError)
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
    # CPython 3.12, first line 147; 44 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 15 (to 40)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  POP_JUMP_IF_TRUE 1 (to 18)
    # 000016  JUMP_BACKWARD 6 (to 6)
    # 000018  LOAD_FAST 1 (run)
    # 000020  POP_JUMP_IF_FALSE 8 (to 38)
    # 000022  PUSH_NULL
    # 000024  LOAD_FAST 2 (log)
    # 000026  LOAD_FAST 3 (job)
    # 000028  CALL 1
    # 000036  POP_TOP
    # 000038  JUMP_BACKWARD 14 (to 12)
    # 000040  END_FOR
    # 000042  RETURN_CONST 0 (None)
def while_and_c(jobs, run, log):
    # FALLBACK code object 20; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.12, first line 155; 36 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_IF_FALSE 14 (to 34)
    # 000006  LOAD_FAST 1 (run)
    # 000008  POP_JUMP_IF_FALSE 11 (to 32)
    # 000010  LOAD_FAST 2 (log)
    # 000012  POP_JUMP_IF_FALSE 8 (to 30)
    # 000014  PUSH_NULL
    # 000016  LOAD_FAST 2 (log)
    # 000018  LOAD_FAST 0 (jobs)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  JUMP_BACKWARD 15 (to 2)
    # 000032  RETURN_CONST 0 (None)
    # 000034  RETURN_CONST 0 (None)
def while_not_c(jobs, run, log):
    # FALLBACK code object 21; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.12, first line 162; 30 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_IF_TRUE 11 (to 28)
    # 000006  LOAD_FAST 2 (log)
    # 000008  POP_JUMP_IF_FALSE 8 (to 26)
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 2 (log)
    # 000014  LOAD_FAST 0 (jobs)
    # 000016  CALL 1
    # 000024  POP_TOP
    # 000026  JUMP_BACKWARD 13 (to 2)
    # 000028  RETURN_CONST 0 (None)
def while_cmp_c(jobs, run, log):
    # FALLBACK code object 22; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.12, first line 169; 36 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  LOAD_FAST 1 (run)
    # 000006  COMPARE_OP 2 (<)
    # 000010  POP_JUMP_IF_FALSE 11 (to 34)
    # 000012  LOAD_FAST 2 (log)
    # 000014  POP_JUMP_IF_FALSE 8 (to 32)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 2 (log)
    # 000020  LOAD_FAST 0 (jobs)
    # 000022  CALL 1
    # 000030  POP_TOP
    # 000032  JUMP_BACKWARD 16 (to 2)
    # 000034  RETURN_CONST 0 (None)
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
    # CPython 3.12, first line 194; 40 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 13 (to 36)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 3 (job)
    # 000016  POP_JUMP_IF_FALSE 8 (to 34)
    # 000018  PUSH_NULL
    # 000020  LOAD_FAST 1 (run)
    # 000022  LOAD_FAST 3 (job)
    # 000024  CALL 1
    # 000032  POP_TOP
    # 000034  JUMP_BACKWARD 12 (to 12)
    # 000036  END_FOR
    # 000038  RETURN_CONST 0 (None)
def while_one_if(jobs, run, log):
    while True:
        if run:
            log(jobs)
        continue
def for_in_while(jobs, run, log):
    # FALLBACK code object 27; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.12, first line 209; 44 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_IF_FALSE 18 (to 42)
    # 000006  LOAD_FAST 0 (jobs)
    # 000008  GET_ITER
    # 000010  FOR_ITER 12 (to 38)
    # 000014  STORE_FAST 3 (job)
    # 000016  LOAD_FAST 3 (job)
    # 000018  POP_JUMP_IF_FALSE 8 (to 36)
    # 000020  PUSH_NULL
    # 000022  LOAD_FAST 1 (run)
    # 000024  LOAD_FAST 3 (job)
    # 000026  CALL 1
    # 000034  POP_TOP
    # 000036  JUMP_BACKWARD 14 (to 10)
    # 000038  END_FOR
    # 000040  JUMP_BACKWARD 20 (to 2)
    # 000042  RETURN_CONST 0 (None)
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
    # CPython 3.12, first line 240; 84 code bytes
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
    # 000050  POP_JUMP_IF_FALSE 11 (to 74)
    # 000052  POP_TOP
    # 000054  PUSH_NULL
    # 000056  LOAD_FAST 2 (log)
    # 000058  LOAD_FAST 3 (job)
    # 000060  CALL 1
    # 000068  POP_TOP
    # 000070  POP_EXCEPT
    # 000072  JUMP_FORWARD 4 (to 82)
    # 000074  RERAISE 0
    # 000076  COPY 3
    # 000078  POP_EXCEPT
    # 000080  RERAISE 1
    # 000082  JUMP_BACKWARD 39 (to 6)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 12 02 92 11 26 05 a5 01 26 05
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
    for job in jobs:
        try:
            try:
                run(job)
            except KeyError:
                pass
        except ValueError:
            continue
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
    # CPython 3.12, first line 298; 114 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 20 (to 50)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  PUSH_NULL
    # 000016  LOAD_FAST 1 (run)
    # 000018  LOAD_FAST 3 (job)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  NOP
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST 2 (log)
    # 000036  LOAD_FAST 3 (job)
    # 000038  CALL 1
    # 000046  POP_TOP
    # 000048  JUMP_BACKWARD 22 (to 6)
    # 000050  END_FOR
    # 000052  RETURN_CONST 0 (None)
    # 000054  PUSH_EXC_INFO
    # 000056  LOAD_GLOBAL 0 (ValueError)
    # 000066  CHECK_EXC_MATCH
    # 000068  POP_JUMP_IF_FALSE 3 (to 76)
    # 000070  POP_TOP
    # 000072  POP_EXCEPT
    # 000074  JUMP_BACKWARD 14 (to 48)
    # 000076  RERAISE 0
    # 000078  COPY 3
    # 000080  POP_EXCEPT
    # 000082  RERAISE 1
    # 000084  PUSH_EXC_INFO
    # 000086  LOAD_GLOBAL 2 (KeyError)
    # 000096  CHECK_EXC_MATCH
    # 000098  POP_JUMP_IF_FALSE 3 (to 106)
    # 000100  POP_TOP
    # 000102  POP_EXCEPT
    # 000104  JUMP_BACKWARD 50 (to 6)
    # 000106  RERAISE 0
    # 000108  COPY 3
    # 000110  POP_EXCEPT
    # 000112  RERAISE 1
    # exception table: 24 encoded bytes (validated)
    # exception bytes +0: 87 08 2a 02 90 08 1b 02 9b 09 27 05 a6 01 27 05
    # exception bytes +16: aa 09 36 05 b5 01 36 05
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
    # CPython 3.12, first line 324; 74 code bytes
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
    # 000050  POP_JUMP_IF_FALSE 7 (to 66)
    # 000052  POP_TOP
    # 000054  LOAD_FAST 3 (job)
    # 000056  SWAP 2
    # 000058  POP_EXCEPT
    # 000060  SWAP 2
    # 000062  POP_TOP
    # 000064  RETURN_VALUE
    # 000066  RERAISE 0
    # 000068  COPY 3
    # 000070  POP_EXCEPT
    # 000072  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 12 02 92 0b 22 05 a1 01 22 05
def try_raise_body(jobs, run, log):
    # FALLBACK code object 38; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 333; 54 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 4 (to 18)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 3 (job)
    # 000016  RAISE_VARARGS 1
    # 000018  END_FOR
    # 000020  RETURN_CONST 0 (None)
    # 000022  PUSH_EXC_INFO
    # 000024  LOAD_GLOBAL 0 (KeyError)
    # 000034  CHECK_EXC_MATCH
    # 000036  POP_JUMP_IF_FALSE 3 (to 44)
    # 000038  POP_TOP
    # 000040  POP_EXCEPT
    # 000042  JUMP_FORWARD 4 (to 52)
    # 000044  RERAISE 0
    # 000046  COPY 3
    # 000048  POP_EXCEPT
    # 000050  RERAISE 1
    # 000052  JUMP_BACKWARD 24 (to 6)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 02 0b 02 8b 09 17 05 96 01 17 05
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
    # CPython 3.12, first line 471; 110 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  LOAD_FAST 0 (jobs)
    # 000008  GET_AITER
    # 000010  GET_ANEXT
    # 000012  LOAD_CONST 0 (None)
    # 000014  SEND 3 (to 24)
    # 000018  YIELD_VALUE 3
    # 000020  RESUME 3
    # 000022  JUMP_BACKWARD_NO_INTERRUPT 5 (to 14)
    # 000024  END_SEND
    # 000026  STORE_FAST 3 (job)
    # 000028  NOP
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 1 (run)
    # 000034  LOAD_FAST 3 (job)
    # 000036  CALL 1
    # 000044  GET_AWAITABLE 0
    # 000046  LOAD_CONST 0 (None)
    # 000048  SEND 3 (to 58)
    # 000052  YIELD_VALUE 3
    # 000054  RESUME 3
    # 000056  JUMP_BACKWARD_NO_INTERRUPT 5 (to 48)
    # 000058  END_SEND
    # 000060  POP_TOP
    # 000062  JUMP_BACKWARD 27 (to 10)
    # 000064  CLEANUP_THROW
    # 000066  JUMP_BACKWARD 22 (to 24)
    # 000068  CLEANUP_THROW
    # 000070  JUMP_BACKWARD 7 (to 58)
    # 000072  PUSH_EXC_INFO
    # 000074  LOAD_GLOBAL 0 (KeyError)
    # 000084  CHECK_EXC_MATCH
    # 000086  POP_JUMP_IF_FALSE 3 (to 94)
    # 000088  POP_TOP
    # 000090  POP_EXCEPT
    # 000092  JUMP_BACKWARD 16 (to 62)
    # 000094  RERAISE 0
    # 000096  COPY 3
    # 000098  POP_EXCEPT
    # 000100  RERAISE 1
    # 000102  END_ASYNC_FOR
    # 000104  RETURN_CONST 0 (None)
    # 000106  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000108  RERAISE 1
    # exception table: 60 encoded bytes (validated)
    # exception bytes +0: 82 03 35 01 85 04 33 02 89 01 20 06 8a 03 33 02
    # exception bytes +16: 8d 01 35 01 8f 0b 24 02 9a 01 22 06 9b 04 24 02
    # exception bytes +32: 9f 01 35 01 a0 01 33 02 a2 01 24 02 a4 09 30 05
    # exception bytes +48: ad 02 35 01 af 01 30 05 b0 05 35 01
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
    # CPython 3.12, first line 547; 70 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 13 (to 36)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  POP_JUMP_IF_FALSE 9 (to 34)
    # 000016  NOP
    # 000018  PUSH_NULL
    # 000020  LOAD_FAST 1 (run)
    # 000022  LOAD_FAST 3 (job)
    # 000024  CALL 1
    # 000032  POP_TOP
    # 000034  JUMP_BACKWARD 15 (to 6)
    # 000036  END_FOR
    # 000038  RETURN_CONST 0 (None)
    # 000040  PUSH_EXC_INFO
    # 000042  LOAD_GLOBAL 0 (KeyError)
    # 000052  CHECK_EXC_MATCH
    # 000054  POP_JUMP_IF_FALSE 3 (to 62)
    # 000056  POP_TOP
    # 000058  POP_EXCEPT
    # 000060  JUMP_BACKWARD 14 (to 34)
    # 000062  RERAISE 0
    # 000064  COPY 3
    # 000066  POP_EXCEPT
    # 000068  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 89 08 14 02 94 09 20 05 9f 01 20 05
def try_in_else_after(jobs, run, log):
    # FALLBACK code object 68; creation site recovered; body unavailable
    # outside jump enters the exit jump of a recovered try
    ...
    # CPython 3.12, first line 557; 88 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 22 (to 54)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  POP_JUMP_IF_FALSE 9 (to 34)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 2 (log)
    # 000020  LOAD_FAST 3 (job)
    # 000022  CALL 1
    # 000030  POP_TOP
    # 000032  JUMP_FORWARD 9 (to 52)
    # 000034  NOP
    # 000036  PUSH_NULL
    # 000038  LOAD_FAST 1 (run)
    # 000040  LOAD_FAST 3 (job)
    # 000042  CALL 1
    # 000050  POP_TOP
    # 000052  JUMP_BACKWARD 24 (to 6)
    # 000054  END_FOR
    # 000056  RETURN_CONST 0 (None)
    # 000058  PUSH_EXC_INFO
    # 000060  LOAD_GLOBAL 0 (KeyError)
    # 000070  CHECK_EXC_MATCH
    # 000072  POP_JUMP_IF_FALSE 3 (to 80)
    # 000074  POP_TOP
    # 000076  POP_EXCEPT
    # 000078  JUMP_BACKWARD 14 (to 52)
    # 000080  RERAISE 0
    # 000082  COPY 3
    # 000084  POP_EXCEPT
    # 000086  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 92 08 1d 02 9d 09 29 05 a8 01 29 05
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
    # CPython 3.12, first line 607; 40 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 13 (to 36)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  GET_ITER
    # 000016  FOR_ITER 6 (to 32)
    # 000020  STORE_FAST 4 (part)
    # 000022  LOAD_FAST 4 (part)
    # 000024  POP_JUMP_IF_TRUE 1 (to 28)
    # 000026  JUMP_BACKWARD 6 (to 16)
    # 000028  POP_TOP
    # 000030  JUMP_BACKWARD 13 (to 6)
    # 000032  END_FOR
    # 000034  JUMP_BACKWARD 15 (to 6)
    # 000036  END_FOR
    # 000038  RETURN_CONST 0 (None)
def match_no_continue(jobs, run, log):
    # FALLBACK code object 74; creation site recovered; body unavailable
    # match pattern leaves unconsumed pattern values
    ...
    # CPython 3.12, first line 614; 76 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 31 (to 72)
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
    # 000042  JUMP_BACKWARD 19 (to 6)
    # 000044  LOAD_CONST 2 (2)
    # 000046  COMPARE_OP 40 (==)
    # 000050  POP_JUMP_IF_TRUE 1 (to 54)
    # 000052  JUMP_BACKWARD 24 (to 6)
    # 000054  PUSH_NULL
    # 000056  LOAD_FAST 2 (log)
    # 000058  LOAD_FAST 3 (job)
    # 000060  CALL 1
    # 000068  POP_TOP
    # 000070  JUMP_BACKWARD 33 (to 6)
    # 000072  END_FOR
    # 000074  RETURN_CONST 0 (None)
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
