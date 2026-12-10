# INCOMPLETE Python module; marked fallback bodies are not recovered source
def with_x(jobs, run, log):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # manager marker and following continue have different compiler cleanup jumps
    ...
    # CPython 3.11, first line 7; 96 code bytes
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
def with_y(jobs, run, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # exception table differs from the recovered source protection stack (input none, source 24/2/1, node 0)
    ...
    # CPython 3.11, first line 15; 96 code bytes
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
    # 000066  JUMP_FORWARD 11 (to 90)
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
    # exception bytes +0: 87 0e 22 05 a2 04 26 09 a9 01 26 09
def with_z(jobs, run, log):
    for job in jobs:
        with log:
            if job:
                run(job)
def with_only_continue(jobs, run, log):
    for job in jobs:
        with log:
            continue
        continue
def with_call_continue(jobs, run, log):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # manager marker and following continue have different compiler cleanup jumps
    ...
    # CPython 3.11, first line 37; 92 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 40 (to 88)
    # 000008  STORE_FAST 3 (job)
    # 000010  LOAD_FAST 2 (log)
    # 000012  BEFORE_WITH
    # 000014  POP_TOP
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 1 (run)
    # 000020  LOAD_FAST 3 (job)
    # 000022  PRECALL 1
    # 000026  CALL 1
    # 000036  POP_TOP
    # 000038  NOP
    # 000040  LOAD_CONST 0 (None)
    # 000042  LOAD_CONST 0 (None)
    # 000044  LOAD_CONST 0 (None)
    # 000046  PRECALL 2
    # 000050  CALL 2
    # 000060  POP_TOP
    # 000062  JUMP_BACKWARD 29 (to 6)
    # 000064  PUSH_EXC_INFO
    # 000066  WITH_EXCEPT_START
    # 000068  POP_JUMP_FORWARD_IF_TRUE 4 (to 78)
    # 000070  RERAISE 2
    # 000072  COPY 3
    # 000074  POP_EXCEPT
    # 000076  RERAISE 1
    # 000078  POP_TOP
    # 000080  POP_EXCEPT
    # 000082  POP_TOP
    # 000084  POP_TOP
    # 000086  JUMP_BACKWARD 41 (to 6)
    # 000088  LOAD_CONST 0 (None)
    # 000090  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 0d 20 05 a0 04 24 09 a7 01 24 09
def with_call_after(jobs, run, log):
    for job in jobs:
        with log:
            run(job)
def with_as_after(jobs, run, log):
    for job in jobs:
        with log as held:
            run(held)
def with_two_after(jobs, run, log):
    for job in jobs:
        with log:
            with run:
                run(job)
def with_in_if_after(jobs, run, log):
    for job in jobs:
        if job:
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
def try_with_after(jobs, run, log):
    for job in jobs:
        try:
            with log:
                run(job)
        except KeyError:
            pass
        continue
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
    # CPython 3.11, first line 102; 34 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 12 (to 30)
    # 000006  PUSH_NULL
    # 000008  LOAD_FAST 1 (run)
    # 000010  LOAD_FAST 0 (jobs)
    # 000012  PRECALL 1
    # 000016  CALL 1
    # 000026  POP_TOP
    # 000028  JUMP_BACKWARD 14 (to 2)
    # 000030  LOAD_CONST 0 (None)
    # 000032  RETURN_VALUE
def while_if_c(jobs, run, log):
    # FALLBACK code object 14; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.11, first line 108; 38 code bytes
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
def while_if_n(jobs, run, log):
    while jobs:
        if run:
            log(jobs)
def while_else_c(jobs, run, log):
    # FALLBACK code object 16; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.11, first line 121; 62 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 26 (to 58)
    # 000006  LOAD_FAST 1 (run)
    # 000008  POP_JUMP_FORWARD_IF_FALSE 12 (to 34)
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 2 (log)
    # 000014  LOAD_FAST 0 (jobs)
    # 000016  PRECALL 1
    # 000020  CALL 1
    # 000030  POP_TOP
    # 000032  JUMP_FORWARD 11 (to 56)
    # 000034  PUSH_NULL
    # 000036  LOAD_FAST 1 (run)
    # 000038  LOAD_FAST 0 (jobs)
    # 000040  PRECALL 1
    # 000044  CALL 1
    # 000054  POP_TOP
    # 000056  JUMP_BACKWARD 28 (to 2)
    # 000058  LOAD_CONST 0 (None)
    # 000060  RETURN_VALUE
def while_try_c(jobs, run, log):
    # FALLBACK code object 17; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 130; 70 code bytes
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
    # 000034  LOAD_GLOBAL 0 (KeyError)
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
    # CPython 3.11, first line 147; 48 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 18 (to 44)
    # 000008  STORE_FAST 3 (job)
    # 000010  LOAD_FAST 3 (job)
    # 000012  POP_JUMP_FORWARD_IF_FALSE 14 (to 42)
    # 000014  LOAD_FAST 1 (run)
    # 000016  POP_JUMP_FORWARD_IF_FALSE 11 (to 40)
    # 000018  PUSH_NULL
    # 000020  LOAD_FAST 2 (log)
    # 000022  LOAD_FAST 3 (job)
    # 000024  PRECALL 1
    # 000028  CALL 1
    # 000038  POP_TOP
    # 000040  JUMP_BACKWARD 16 (to 10)
    # 000042  JUMP_BACKWARD 19 (to 6)
    # 000044  LOAD_CONST 0 (None)
    # 000046  RETURN_VALUE
def while_and_c(jobs, run, log):
    # FALLBACK code object 20; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.11, first line 155; 46 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 16 (to 38)
    # 000006  LOAD_FAST 1 (run)
    # 000008  POP_JUMP_FORWARD_IF_FALSE 16 (to 42)
    # 000010  LOAD_FAST 2 (log)
    # 000012  POP_JUMP_FORWARD_IF_FALSE 11 (to 36)
    # 000014  PUSH_NULL
    # 000016  LOAD_FAST 2 (log)
    # 000018  LOAD_FAST 0 (jobs)
    # 000020  PRECALL 1
    # 000024  CALL 1
    # 000034  POP_TOP
    # 000036  JUMP_BACKWARD 18 (to 2)
    # 000038  LOAD_CONST 0 (None)
    # 000040  RETURN_VALUE
    # 000042  LOAD_CONST 0 (None)
    # 000044  RETURN_VALUE
def while_not_c(jobs, run, log):
    # FALLBACK code object 21; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.11, first line 162; 38 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_FORWARD_IF_TRUE 14 (to 34)
    # 000006  LOAD_FAST 2 (log)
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
def while_cmp_c(jobs, run, log):
    # FALLBACK code object 22; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.11, first line 169; 46 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  LOAD_FAST 1 (run)
    # 000006  COMPARE_OP 0 (<)
    # 000012  POP_JUMP_FORWARD_IF_FALSE 14 (to 42)
    # 000014  LOAD_FAST 2 (log)
    # 000016  POP_JUMP_FORWARD_IF_FALSE 11 (to 40)
    # 000018  PUSH_NULL
    # 000020  LOAD_FAST 2 (log)
    # 000022  LOAD_FAST 0 (jobs)
    # 000024  PRECALL 1
    # 000028  CALL 1
    # 000038  POP_TOP
    # 000040  JUMP_BACKWARD 20 (to 2)
    # 000042  LOAD_CONST 0 (None)
    # 000044  RETURN_VALUE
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
    # CPython 3.11, first line 194; 44 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 16 (to 40)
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
    # 000038  JUMP_BACKWARD 15 (to 10)
    # 000040  LOAD_CONST 0 (None)
    # 000042  RETURN_VALUE
def while_one_if(jobs, run, log):
    while True:
        if run:
            log(jobs)
        continue
def for_in_while(jobs, run, log):
    # FALLBACK code object 27; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.11, first line 209; 48 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 19 (to 44)
    # 000006  LOAD_FAST 0 (jobs)
    # 000008  GET_ITER
    # 000010  FOR_ITER 15 (to 42)
    # 000012  STORE_FAST 3 (job)
    # 000014  LOAD_FAST 3 (job)
    # 000016  POP_JUMP_FORWARD_IF_FALSE 11 (to 40)
    # 000018  PUSH_NULL
    # 000020  LOAD_FAST 1 (run)
    # 000022  LOAD_FAST 3 (job)
    # 000024  PRECALL 1
    # 000028  CALL 1
    # 000038  POP_TOP
    # 000040  JUMP_BACKWARD 16 (to 10)
    # 000042  JUMP_BACKWARD 21 (to 2)
    # 000044  LOAD_CONST 0 (None)
    # 000046  RETURN_VALUE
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
    for job in jobs:
        try:
            run(job)
            continue
        except KeyError:
            log(job)
        continue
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
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.11, first line 298; 130 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 59 (to 126)
    # 000008  STORE_FAST 3 (job)
    # 000010  NOP
    # 000012  PUSH_NULL
    # 000014  LOAD_FAST 1 (run)
    # 000016  LOAD_FAST 3 (job)
    # 000018  PRECALL 1
    # 000022  CALL 1
    # 000032  POP_TOP
    # 000034  NOP
    # 000036  PUSH_NULL
    # 000038  LOAD_FAST 2 (log)
    # 000040  LOAD_FAST 3 (job)
    # 000042  PRECALL 1
    # 000046  CALL 1
    # 000056  POP_TOP
    # 000058  JUMP_FORWARD 16 (to 92)
    # 000060  PUSH_EXC_INFO
    # 000062  LOAD_GLOBAL 0 (ValueError)
    # 000074  CHECK_EXC_MATCH
    # 000076  POP_JUMP_FORWARD_IF_FALSE 3 (to 84)
    # 000078  POP_TOP
    # 000080  POP_EXCEPT
    # 000082  JUMP_FORWARD 4 (to 92)
    # 000084  RERAISE 0
    # 000086  COPY 3
    # 000088  POP_EXCEPT
    # 000090  RERAISE 1
    # 000092  JUMP_BACKWARD 44 (to 6)
    # 000094  PUSH_EXC_INFO
    # 000096  LOAD_GLOBAL 2 (KeyError)
    # 000108  CHECK_EXC_MATCH
    # 000110  POP_JUMP_FORWARD_IF_FALSE 3 (to 118)
    # 000112  POP_TOP
    # 000114  POP_EXCEPT
    # 000116  JUMP_BACKWARD 56 (to 6)
    # 000118  RERAISE 0
    # 000120  COPY 3
    # 000122  POP_EXCEPT
    # 000124  RERAISE 1
    # 000126  LOAD_CONST 0 (None)
    # 000128  RETURN_VALUE
    # exception table: 24 encoded bytes (validated)
    # exception bytes +0: 86 0b 2f 02 92 0b 1e 02 9e 0a 2b 05 aa 01 2b 05
    # exception bytes +16: af 0a 3c 05 bb 01 3c 05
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
    # CPython 3.11, first line 324; 82 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 35 (to 78)
    # 000008  STORE_FAST 3 (job)
    # 000010  NOP
    # 000012  PUSH_NULL
    # 000014  LOAD_FAST 1 (run)
    # 000016  LOAD_FAST 3 (job)
    # 000018  PRECALL 1
    # 000022  CALL 1
    # 000032  POP_TOP
    # 000034  JUMP_FORWARD 20 (to 76)
    # 000036  PUSH_EXC_INFO
    # 000038  LOAD_GLOBAL 0 (KeyError)
    # 000050  CHECK_EXC_MATCH
    # 000052  POP_JUMP_FORWARD_IF_FALSE 7 (to 68)
    # 000054  POP_TOP
    # 000056  LOAD_FAST 3 (job)
    # 000058  SWAP 2
    # 000060  POP_EXCEPT
    # 000062  SWAP 2
    # 000064  POP_TOP
    # 000066  RETURN_VALUE
    # 000068  RERAISE 0
    # 000070  COPY 3
    # 000072  POP_EXCEPT
    # 000074  RERAISE 1
    # 000076  JUMP_BACKWARD 36 (to 6)
    # 000078  LOAD_CONST 0 (None)
    # 000080  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 86 0b 12 02 92 0c 23 05 a2 01 23 05
def try_raise_body(jobs, run, log):
    # FALLBACK code object 38; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 333; 54 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 21 (to 50)
    # 000008  STORE_FAST 3 (job)
    # 000010  NOP
    # 000012  LOAD_FAST 3 (job)
    # 000014  RAISE_VARARGS 1
    # 000016  PUSH_EXC_INFO
    # 000018  LOAD_GLOBAL 0 (KeyError)
    # 000030  CHECK_EXC_MATCH
    # 000032  POP_JUMP_FORWARD_IF_FALSE 3 (to 40)
    # 000034  POP_TOP
    # 000036  POP_EXCEPT
    # 000038  JUMP_FORWARD 4 (to 48)
    # 000040  RERAISE 0
    # 000042  COPY 3
    # 000044  POP_EXCEPT
    # 000046  RERAISE 1
    # 000048  JUMP_BACKWARD 22 (to 6)
    # 000050  LOAD_CONST 0 (None)
    # 000052  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 86 02 08 02 88 0a 15 05 94 01 15 05
def try_break_handler(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except KeyError:
            return None
        continue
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
        if job and run:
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
async def async_try(jobs, run, log):
    async for job in jobs:
        try:
            await run(job)
        except KeyError:
            pass
        continue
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
    return None
def raise_arm(jobs, run, log):
    for job in jobs:
        if job:
            raise job
    return None
def break_arm(jobs, run, log):
    for job in jobs:
        if job:
            return None
    return None
def continue_arm(jobs, run, log):
    for job in jobs:
        if job:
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
    for job in jobs:
        if job:
            try:
                run(job)
            except KeyError:
                pass
        continue
def try_in_else_after(jobs, run, log):
    for job in jobs:
        if job:
            log(job)
        else:
            try:
                run(job)
            except KeyError:
                pass
        pass
def try_in_with_after(jobs, run, log):
    for job in jobs:
        with log:
            try:
                run(job)
            except KeyError:
                pass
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
            if part:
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
    for job in jobs:
        for part in job:
            if part:
                break
    return None
def match_no_continue(jobs, run, log):
    for job in jobs:
        match job:
            case 1:
                run(job)
                continue
            case 2:
                log(job)
                continue
            case _: continue
    return None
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
