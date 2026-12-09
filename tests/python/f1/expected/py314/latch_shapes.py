# INCOMPLETE Python module; marked fallback bodies are not recovered source
def with_x(jobs, run, log):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # exception table differs from the recovered source protection stack (input 27/3/1, source none, node 9)
    ...
    # CPython 3.14, first line 7; 136 code bytes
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
def with_y(jobs, run, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # exception table differs from the recovered source protection stack (input none, source 27/3/1, node 0)
    ...
    # CPython 3.14, first line 15; 134 code bytes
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
    # 000126  JUMP_BACKWARD_NO_INTERRUPT 22 (to 84)
    # 000128  COPY 3
    # 000130  POP_EXCEPT
    # 000132  RERAISE 1
    # exception table: 9 encoded bytes (validated)
    # exception bytes +0: 90 11 30 07 b0 0b 41 00 0b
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
    # exception table differs from the recovered source protection stack (input 24/3/1, source none, node 9)
    ...
    # CPython 3.14, first line 37; 120 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 31 (to 72)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST_BORROW 2 (log)
    # 000014  COPY 1
    # 000016  LOAD_SPECIAL 1 (__exit__)
    # 000018  SWAP 2
    # 000020  SWAP 3
    # 000022  LOAD_SPECIAL 0 (__enter__)
    # 000024  CALL 0
    # 000032  POP_TOP
    # 000034  LOAD_FAST_BORROW 1 (run)
    # 000036  PUSH_NULL
    # 000038  LOAD_FAST_BORROW 3 (job)
    # 000040  CALL 1
    # 000048  POP_TOP
    # 000050  NOP
    # 000052  LOAD_CONST 0 (None)
    # 000054  LOAD_CONST 0 (None)
    # 000056  LOAD_CONST 0 (None)
    # 000058  CALL 3
    # 000066  POP_TOP
    # 000068  JUMP_BACKWARD 33 (to 6)
    # 000072  END_FOR
    # 000074  POP_ITER
    # 000076  LOAD_CONST 0 (None)
    # 000078  RETURN_VALUE
    # 000080  PUSH_EXC_INFO
    # 000082  WITH_EXCEPT_START
    # 000084  TO_BOOL
    # 000092  POP_JUMP_IF_TRUE 2 (to 100)
    # 000096  NOT_TAKEN
    # 000098  RERAISE 2
    # 000100  POP_TOP
    # 000102  POP_EXCEPT
    # 000104  POP_TOP
    # 000106  POP_TOP
    # 000108  POP_TOP
    # 000110  JUMP_BACKWARD 54 (to 6)
    # 000114  COPY 3
    # 000116  POP_EXCEPT
    # 000118  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 90 0a 28 07 a8 0b 39 0b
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
    # 3.14 with suppression shares a loop backedge
    ...
    # CPython 3.14, first line 83; 152 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 31 (to 72)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 2 (log)
    # 000016  COPY 1
    # 000018  LOAD_SPECIAL 1 (__exit__)
    # 000020  SWAP 2
    # 000022  SWAP 3
    # 000024  LOAD_SPECIAL 0 (__enter__)
    # 000026  CALL 0
    # 000034  POP_TOP
    # 000036  LOAD_FAST_BORROW 1 (run)
    # 000038  PUSH_NULL
    # 000040  LOAD_FAST_BORROW 3 (job)
    # 000042  CALL 1
    # 000050  POP_TOP
    # 000052  LOAD_CONST 0 (None)
    # 000054  LOAD_CONST 0 (None)
    # 000056  LOAD_CONST 0 (None)
    # 000058  CALL 3
    # 000066  POP_TOP
    # 000068  JUMP_BACKWARD 33 (to 6)
    # 000072  END_FOR
    # 000074  POP_ITER
    # 000076  LOAD_CONST 0 (None)
    # 000078  RETURN_VALUE
    # 000080  PUSH_EXC_INFO
    # 000082  WITH_EXCEPT_START
    # 000084  TO_BOOL
    # 000092  POP_JUMP_IF_TRUE 2 (to 100)
    # 000096  NOT_TAKEN
    # 000098  RERAISE 2
    # 000100  POP_TOP
    # 000102  POP_EXCEPT
    # 000104  POP_TOP
    # 000106  POP_TOP
    # 000108  POP_TOP
    # 000110  JUMP_BACKWARD_NO_INTERRUPT 22 (to 68)
    # 000112  COPY 3
    # 000114  POP_EXCEPT
    # 000116  RERAISE 1
    # 000118  PUSH_EXC_INFO
    # 000120  LOAD_GLOBAL 0 (KeyError)
    # 000130  CHECK_EXC_MATCH
    # 000132  POP_JUMP_IF_FALSE 4 (to 144)
    # 000136  NOT_TAKEN
    # 000138  POP_TOP
    # 000140  POP_EXCEPT
    # 000142  JUMP_BACKWARD_NO_INTERRUPT 38 (to 68)
    # 000144  RERAISE 0
    # 000146  COPY 3
    # 000148  POP_EXCEPT
    # 000150  RERAISE 1
    # exception table: 35 encoded bytes (validated)
    # exception bytes +0: 87 0a 3b 02 91 09 28 07 9a 08 3b 02 a8 0b 38 0b
    # exception bytes +16: b3 04 3b 02 b8 03 3b 02 bb 0b 41 09 05 c1 08 01
    # exception bytes +32: 41 09 05
def with_mid(jobs, run, log):
    for job in jobs:
        if job:
            with log:
                run(job)
            continue
        log(job)
def while_plain(jobs, run, log):
    while jobs:
        run(jobs)
    return None
def while_if_c(jobs, run, log):
    while jobs:
        if run:
            log(jobs)
        continue
    return None
def while_if_n(jobs, run, log):
    while jobs:
        if not run:
            continue
        log(jobs)
    return None
def while_else_c(jobs, run, log):
    while jobs:
        if run:
            log(jobs)
        else:
            run(jobs)
        continue
    return None
def while_try_c(jobs, run, log):
    # FALLBACK code object 17; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 130; 78 code bytes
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
    # 000046  LOAD_GLOBAL 0 (KeyError)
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
def while_try_n(jobs, run, log):
    # FALLBACK code object 18; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 139; 80 code bytes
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
    # 000046  LOAD_GLOBAL 0 (KeyError)
    # 000056  CHECK_EXC_MATCH
    # 000058  POP_JUMP_IF_FALSE 5 (to 72)
    # 000062  NOT_TAKEN
    # 000064  POP_TOP
    # 000066  POP_EXCEPT
    # 000068  JUMP_BACKWARD 35 (to 2)
    # 000072  RERAISE 0
    # 000074  COPY 3
    # 000076  POP_EXCEPT
    # 000078  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 8a 08 16 00 96 0b 25 03 a4 01 25 03
def while_nested_c(jobs, run, log):
    # FALLBACK code object 19; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.14, first line 147; 76 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 29 (to 68)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST_BORROW 3 (job)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_TRUE 3 (to 32)
    # 000026  NOT_TAKEN
    # 000028  JUMP_BACKWARD 13 (to 6)
    # 000032  LOAD_FAST_BORROW 1 (run)
    # 000034  TO_BOOL
    # 000042  POP_JUMP_IF_FALSE 9 (to 64)
    # 000046  NOT_TAKEN
    # 000048  LOAD_FAST_BORROW 2 (log)
    # 000050  PUSH_NULL
    # 000052  LOAD_FAST_BORROW 3 (job)
    # 000054  CALL 1
    # 000062  POP_TOP
    # 000064  JUMP_BACKWARD 28 (to 12)
    # 000068  END_FOR
    # 000070  POP_ITER
    # 000072  LOAD_CONST 0 (None)
    # 000074  RETURN_VALUE
def while_and_c(jobs, run, log):
    # FALLBACK code object 20; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.14, first line 155; 78 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 29 (to 74)
    # 000016  NOT_TAKEN
    # 000018  LOAD_FAST_BORROW 1 (run)
    # 000020  TO_BOOL
    # 000028  POP_JUMP_IF_FALSE 19 (to 70)
    # 000032  NOT_TAKEN
    # 000034  LOAD_FAST_BORROW 2 (log)
    # 000036  TO_BOOL
    # 000044  POP_JUMP_IF_FALSE 9 (to 66)
    # 000048  NOT_TAKEN
    # 000050  LOAD_FAST_BORROW 2 (log)
    # 000052  PUSH_NULL
    # 000054  LOAD_FAST_BORROW 0 (jobs)
    # 000056  CALL 1
    # 000064  POP_TOP
    # 000066  JUMP_BACKWARD 34 (to 2)
    # 000070  LOAD_CONST 0 (None)
    # 000072  RETURN_VALUE
    # 000074  LOAD_CONST 0 (None)
    # 000076  RETURN_VALUE
def while_not_c(jobs, run, log):
    while not jobs:
        if log:
            log(jobs)
        continue
    return None
def while_cmp_c(jobs, run, log):
    while jobs < run:
        if log:
            log(jobs)
        continue
    return None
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
    # CPython 3.14, first line 194; 58 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 20 (to 50)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 3 (job)
    # 000016  TO_BOOL
    # 000024  POP_JUMP_IF_FALSE 9 (to 46)
    # 000028  NOT_TAKEN
    # 000030  LOAD_FAST_BORROW 1 (run)
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST_BORROW 3 (job)
    # 000036  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_BACKWARD 19 (to 12)
    # 000050  END_FOR
    # 000052  POP_ITER
    # 000054  LOAD_CONST 1 (None)
    # 000056  RETURN_VALUE
def while_one_if(jobs, run, log):
    # FALLBACK code object 26; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.14, first line 202; 40 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 1 (run)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 9 (to 36)
    # 000018  NOT_TAKEN
    # 000020  LOAD_FAST_BORROW 2 (log)
    # 000022  PUSH_NULL
    # 000024  LOAD_FAST_BORROW 0 (jobs)
    # 000026  CALL 1
    # 000034  POP_TOP
    # 000036  JUMP_BACKWARD 19 (to 2)
def for_in_while(jobs, run, log):
    while jobs:
        for job in jobs:
            if job:
                run(job)
            continue
    return None
def match_case_c(jobs, run, log):
    # FALLBACK code object 28; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.14, first line 218; 94 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 38 (to 86)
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
    # 000046  JUMP_FORWARD 17 (to 82)
    # 000048  LOAD_SMALL_INT 2
    # 000050  COMPARE_OP 88 (bool(==))
    # 000054  POP_JUMP_IF_FALSE 10 (to 78)
    # 000058  NOT_TAKEN
    # 000060  LOAD_FAST_BORROW 2 (log)
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST_BORROW 3 (job)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  JUMP_FORWARD 2 (to 82)
    # 000078  NOP
    # 000080  NOP
    # 000082  JUMP_BACKWARD 40 (to 6)
    # 000086  END_FOR
    # 000088  POP_ITER
    # 000090  LOAD_CONST 1 (None)
    # 000092  RETURN_VALUE
def match_seq_c(jobs, run, log):
    # FALLBACK code object 29; creation site recovered; body unavailable
    # match pattern leaves unconsumed pattern values
    ...
    # CPython 3.14, first line 230; 92 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 37 (to 84)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  MATCH_SEQUENCE
    # 000016  POP_JUMP_IF_FALSE 20 (to 60)
    # 000020  NOT_TAKEN
    # 000022  GET_LEN
    # 000024  LOAD_SMALL_INT 2
    # 000026  COMPARE_OP 72 (==)
    # 000030  POP_JUMP_IF_FALSE 13 (to 60)
    # 000034  NOT_TAKEN
    # 000036  UNPACK_SEQUENCE 2
    # 000040  STORE_FAST_STORE_FAST 69 (a, b)
    # 000042  LOAD_FAST_BORROW 1 (run)
    # 000044  PUSH_NULL
    # 000046  LOAD_FAST_BORROW 4 (a)
    # 000048  CALL 1
    # 000056  POP_TOP
    # 000058  JUMP_FORWARD 10 (to 80)
    # 000060  POP_TOP
    # 000062  NOP
    # 000064  LOAD_FAST_BORROW 2 (log)
    # 000066  PUSH_NULL
    # 000068  LOAD_FAST_BORROW 3 (job)
    # 000070  CALL 1
    # 000078  POP_TOP
    # 000080  JUMP_BACKWARD 39 (to 6)
    # 000084  END_FOR
    # 000086  POP_ITER
    # 000088  LOAD_CONST 1 (None)
    # 000090  RETURN_VALUE
def try_else_only(jobs, run, log):
    # FALLBACK code object 30; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 240; 96 code bytes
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
    # 000056  POP_JUMP_IF_FALSE 12 (to 84)
    # 000060  NOT_TAKEN
    # 000062  POP_TOP
    # 000064  LOAD_FAST 2 (log)
    # 000066  PUSH_NULL
    # 000068  LOAD_FAST 3 (job)
    # 000070  CALL 1
    # 000078  POP_TOP
    # 000080  POP_EXCEPT
    # 000082  JUMP_FORWARD 4 (to 92)
    # 000084  RERAISE 0
    # 000086  COPY 3
    # 000088  POP_EXCEPT
    # 000090  RERAISE 1
    # 000092  JUMP_BACKWARD 45 (to 6)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 15 02 95 13 2b 05 aa 01 2b 05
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
    # CPython 3.14, first line 274; 114 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 13 (to 36)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  NOP
    # 000016  LOAD_FAST_BORROW 1 (run)
    # 000018  PUSH_NULL
    # 000020  LOAD_FAST_BORROW 3 (job)
    # 000022  CALL 1
    # 000030  POP_TOP
    # 000032  JUMP_BACKWARD 15 (to 6)
    # 000036  END_FOR
    # 000038  POP_ITER
    # 000040  LOAD_CONST 0 (None)
    # 000042  RETURN_VALUE
    # 000044  PUSH_EXC_INFO
    # 000046  LOAD_GLOBAL 0 (KeyError)
    # 000056  CHECK_EXC_MATCH
    # 000058  POP_JUMP_IF_FALSE 4 (to 70)
    # 000062  NOT_TAKEN
    # 000064  POP_TOP
    # 000066  POP_EXCEPT
    # 000068  JUMP_BACKWARD_NO_INTERRUPT 19 (to 32)
    # 000070  RERAISE 0
    # 000072  COPY 3
    # 000074  POP_EXCEPT
    # 000076  RERAISE 1
    # 000078  PUSH_EXC_INFO
    # 000080  LOAD_GLOBAL 2 (ValueError)
    # 000090  CHECK_EXC_MATCH
    # 000092  POP_JUMP_IF_FALSE 5 (to 106)
    # 000096  NOT_TAKEN
    # 000098  POP_TOP
    # 000100  POP_EXCEPT
    # 000102  JUMP_BACKWARD 50 (to 6)
    # 000106  RERAISE 0
    # 000108  COPY 3
    # 000110  POP_EXCEPT
    # 000112  RERAISE 1
    # exception table: 28 encoded bytes (validated)
    # exception bytes +0: 88 08 16 02 96 0b 24 05 a1 02 27 02 a3 01 24 05
    # exception bytes +16: a4 03 27 02 a7 0b 36 05 b5 01 36 05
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
    # CPython 3.14, first line 298; 130 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 21 (to 52)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST_BORROW 3 (job)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  NOP
    # 000032  LOAD_FAST_BORROW 2 (log)
    # 000034  PUSH_NULL
    # 000036  LOAD_FAST_BORROW 3 (job)
    # 000038  CALL 1
    # 000046  POP_TOP
    # 000048  JUMP_BACKWARD 23 (to 6)
    # 000052  END_FOR
    # 000054  POP_ITER
    # 000056  LOAD_CONST 0 (None)
    # 000058  RETURN_VALUE
    # 000060  PUSH_EXC_INFO
    # 000062  LOAD_GLOBAL 0 (ValueError)
    # 000072  CHECK_EXC_MATCH
    # 000074  POP_JUMP_IF_FALSE 4 (to 86)
    # 000078  NOT_TAKEN
    # 000080  POP_TOP
    # 000082  POP_EXCEPT
    # 000084  JUMP_BACKWARD_NO_INTERRUPT 19 (to 48)
    # 000086  RERAISE 0
    # 000088  COPY 3
    # 000090  POP_EXCEPT
    # 000092  RERAISE 1
    # 000094  PUSH_EXC_INFO
    # 000096  LOAD_GLOBAL 2 (KeyError)
    # 000106  CHECK_EXC_MATCH
    # 000108  POP_JUMP_IF_FALSE 5 (to 122)
    # 000112  NOT_TAKEN
    # 000114  POP_TOP
    # 000116  POP_EXCEPT
    # 000118  JUMP_BACKWARD 58 (to 6)
    # 000122  RERAISE 0
    # 000124  COPY 3
    # 000126  POP_EXCEPT
    # 000128  RERAISE 1
    # exception table: 24 encoded bytes (validated)
    # exception bytes +0: 87 08 2f 02 90 08 1e 02 9e 0b 2c 05 ab 01 2c 05
    # exception bytes +16: af 0b 3e 05 bd 01 3e 05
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
    # CPython 3.14, first line 324; 84 code bytes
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
    # 000056  POP_JUMP_IF_FALSE 8 (to 76)
    # 000060  NOT_TAKEN
    # 000062  POP_TOP
    # 000064  LOAD_FAST 3 (job)
    # 000066  SWAP 2
    # 000068  POP_EXCEPT
    # 000070  SWAP 2
    # 000072  POP_TOP
    # 000074  RETURN_VALUE
    # 000076  RERAISE 0
    # 000078  COPY 3
    # 000080  POP_EXCEPT
    # 000082  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 15 02 95 0d 27 05 a6 01 27 05
def try_raise_body(jobs, run, log):
    # FALLBACK code object 38; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 333; 64 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 4 (to 18)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 3 (job)
    # 000016  RAISE_VARARGS 1
    # 000018  END_FOR
    # 000020  POP_ITER
    # 000022  LOAD_CONST 0 (None)
    # 000024  RETURN_VALUE
    # 000026  PUSH_EXC_INFO
    # 000028  LOAD_GLOBAL 0 (KeyError)
    # 000038  CHECK_EXC_MATCH
    # 000040  POP_JUMP_IF_FALSE 4 (to 52)
    # 000044  NOT_TAKEN
    # 000046  POP_TOP
    # 000048  POP_EXCEPT
    # 000050  JUMP_FORWARD 4 (to 60)
    # 000052  RERAISE 0
    # 000054  COPY 3
    # 000056  POP_EXCEPT
    # 000058  RERAISE 1
    # 000060  JUMP_BACKWARD 29 (to 6)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 02 0d 02 8d 0b 1b 05 9a 01 1b 05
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
    # FALLBACK code object 54; creation site recovered; body unavailable
    # 3.14 with suppression shares a loop backedge
    ...
    # CPython 3.14, first line 464; 182 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  LOAD_FAST_BORROW 0 (jobs)
    # 000008  GET_ITER
    # 000010  FOR_ITER 46 (to 106)
    # 000014  STORE_FAST 3 (job)
    # 000016  LOAD_FAST 2 (log)
    # 000018  COPY 1
    # 000020  LOAD_SPECIAL 3 (__aexit__)
    # 000022  SWAP 2
    # 000024  SWAP 3
    # 000026  LOAD_SPECIAL 2 (__aenter__)
    # 000028  CALL 0
    # 000036  GET_AWAITABLE 1
    # 000038  LOAD_CONST 0 (None)
    # 000040  SEND 3 (to 50)
    # 000044  YIELD_VALUE 1
    # 000046  RESUME 3
    # 000048  JUMP_BACKWARD_NO_INTERRUPT 5 (to 40)
    # 000050  END_SEND
    # 000052  POP_TOP
    # 000054  LOAD_FAST_BORROW 1 (run)
    # 000056  PUSH_NULL
    # 000058  LOAD_FAST_BORROW 3 (job)
    # 000060  CALL 1
    # 000068  POP_TOP
    # 000070  LOAD_CONST 0 (None)
    # 000072  LOAD_CONST 0 (None)
    # 000074  LOAD_CONST 0 (None)
    # 000076  CALL 3
    # 000084  GET_AWAITABLE 2
    # 000086  LOAD_CONST 0 (None)
    # 000088  SEND 3 (to 98)
    # 000092  YIELD_VALUE 1
    # 000094  RESUME 3
    # 000096  JUMP_BACKWARD_NO_INTERRUPT 5 (to 88)
    # 000098  END_SEND
    # 000100  POP_TOP
    # 000102  JUMP_BACKWARD 48 (to 10)
    # 000106  END_FOR
    # 000108  POP_ITER
    # 000110  LOAD_CONST 0 (None)
    # 000112  RETURN_VALUE
    # 000114  CLEANUP_THROW
    # 000116  JUMP_BACKWARD_NO_INTERRUPT 34 (to 50)
    # 000118  CLEANUP_THROW
    # 000120  JUMP_BACKWARD_NO_INTERRUPT 12 (to 98)
    # 000122  PUSH_EXC_INFO
    # 000124  WITH_EXCEPT_START
    # 000126  GET_AWAITABLE 2
    # 000128  LOAD_CONST 0 (None)
    # 000130  SEND 4 (to 142)
    # 000134  YIELD_VALUE 1
    # 000136  RESUME 3
    # 000138  JUMP_BACKWARD_NO_INTERRUPT 5 (to 130)
    # 000140  CLEANUP_THROW
    # 000142  END_SEND
    # 000144  TO_BOOL
    # 000152  POP_JUMP_IF_TRUE 2 (to 160)
    # 000156  NOT_TAKEN
    # 000158  RERAISE 2
    # 000160  POP_TOP
    # 000162  POP_EXCEPT
    # 000164  POP_TOP
    # 000166  POP_TOP
    # 000168  POP_TOP
    # 000170  JUMP_BACKWARD_NO_INTERRUPT 35 (to 102)
    # 000172  COPY 3
    # 000174  POP_EXCEPT
    # 000176  RERAISE 1
    # 000178  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000180  RERAISE 1
    # exception table: 66 encoded bytes (validated)
    # exception bytes +0: 82 14 41 19 01 96 01 39 0a 97 03 41 19 01 9a 09
    # exception bytes +16: 3d 07 a3 0b 41 19 01 ae 01 3b 06 af 0b 41 19 01
    # exception bytes +32: bb 01 41 19 01 bd 06 41 16 0b c1 03 01 41 06 10
    # exception bytes +48: c1 04 0a 41 16 0b c1 0f 02 41 16 0b c1 11 08 41
    # exception bytes +64: 19 01
async def async_try(jobs, run, log):
    # FALLBACK code object 55; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 471; 120 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  LOAD_FAST_BORROW 0 (jobs)
    # 000008  GET_AITER
    # 000010  GET_ANEXT
    # 000012  LOAD_CONST 0 (None)
    # 000014  SEND 3 (to 24)
    # 000018  YIELD_VALUE 1
    # 000020  RESUME 3
    # 000022  JUMP_BACKWARD_NO_INTERRUPT 5 (to 14)
    # 000024  END_SEND
    # 000026  NOT_TAKEN
    # 000028  STORE_FAST 3 (job)
    # 000030  NOP
    # 000032  LOAD_FAST_BORROW 1 (run)
    # 000034  PUSH_NULL
    # 000036  LOAD_FAST_BORROW 3 (job)
    # 000038  CALL 1
    # 000046  GET_AWAITABLE 0
    # 000048  LOAD_CONST 0 (None)
    # 000050  SEND 3 (to 60)
    # 000054  YIELD_VALUE 1
    # 000056  RESUME 3
    # 000058  JUMP_BACKWARD_NO_INTERRUPT 5 (to 50)
    # 000060  END_SEND
    # 000062  POP_TOP
    # 000064  JUMP_BACKWARD 29 (to 10)
    # 000068  CLEANUP_THROW
    # 000070  JUMP_BACKWARD_NO_INTERRUPT 24 (to 24)
    # 000072  CLEANUP_THROW
    # 000074  JUMP_BACKWARD_NO_INTERRUPT 8 (to 60)
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 0 (KeyError)
    # 000088  CHECK_EXC_MATCH
    # 000090  POP_JUMP_IF_FALSE 4 (to 102)
    # 000094  NOT_TAKEN
    # 000096  POP_TOP
    # 000098  POP_EXCEPT
    # 000100  JUMP_BACKWARD_NO_INTERRUPT 19 (to 64)
    # 000102  RERAISE 0
    # 000104  COPY 3
    # 000106  POP_EXCEPT
    # 000108  RERAISE 1
    # 000110  END_ASYNC_FOR 44 (from 24)
    # 000112  LOAD_CONST 0 (None)
    # 000114  RETURN_VALUE
    # 000116  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000118  RERAISE 1
    # exception table: 60 encoded bytes (validated)
    # exception bytes +0: 82 03 3a 01 85 04 37 02 89 01 22 06 8a 03 37 02
    # exception bytes +16: 8d 02 3a 01 90 0b 26 02 9b 01 24 06 9c 04 26 02
    # exception bytes +32: a0 02 3a 01 a2 01 37 02 a4 01 26 02 a6 0b 34 05
    # exception bytes +48: b1 02 3a 01 b3 01 34 05 b4 06 3a 01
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
    # CPython 3.14, first line 547; 92 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 20 (to 50)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST_BORROW 3 (job)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_FALSE 10 (to 46)
    # 000026  NOT_TAKEN
    # 000028  NOP
    # 000030  LOAD_FAST_BORROW 1 (run)
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST_BORROW 3 (job)
    # 000036  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_BACKWARD 22 (to 6)
    # 000050  END_FOR
    # 000052  POP_ITER
    # 000054  LOAD_CONST 0 (None)
    # 000056  RETURN_VALUE
    # 000058  PUSH_EXC_INFO
    # 000060  LOAD_GLOBAL 0 (KeyError)
    # 000070  CHECK_EXC_MATCH
    # 000072  POP_JUMP_IF_FALSE 4 (to 84)
    # 000076  NOT_TAKEN
    # 000078  POP_TOP
    # 000080  POP_EXCEPT
    # 000082  JUMP_BACKWARD_NO_INTERRUPT 19 (to 46)
    # 000084  RERAISE 0
    # 000086  COPY 3
    # 000088  POP_EXCEPT
    # 000090  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 8f 08 1d 02 9d 0b 2b 05 aa 01 2b 05
def try_in_else_after(jobs, run, log):
    # FALLBACK code object 68; creation site recovered; body unavailable
    # outside jump enters the exit jump of a recovered try
    ...
    # CPython 3.14, first line 557; 110 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 29 (to 68)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST_BORROW 3 (job)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_FALSE 10 (to 46)
    # 000026  NOT_TAKEN
    # 000028  LOAD_FAST_BORROW 2 (log)
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST_BORROW 3 (job)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  JUMP_FORWARD 9 (to 64)
    # 000046  NOP
    # 000048  LOAD_FAST_BORROW 1 (run)
    # 000050  PUSH_NULL
    # 000052  LOAD_FAST_BORROW 3 (job)
    # 000054  CALL 1
    # 000062  POP_TOP
    # 000064  JUMP_BACKWARD 31 (to 6)
    # 000068  END_FOR
    # 000070  POP_ITER
    # 000072  LOAD_CONST 0 (None)
    # 000074  RETURN_VALUE
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 0 (KeyError)
    # 000088  CHECK_EXC_MATCH
    # 000090  POP_JUMP_IF_FALSE 4 (to 102)
    # 000094  NOT_TAKEN
    # 000096  POP_TOP
    # 000098  POP_EXCEPT
    # 000100  JUMP_BACKWARD_NO_INTERRUPT 19 (to 64)
    # 000102  RERAISE 0
    # 000104  COPY 3
    # 000106  POP_EXCEPT
    # 000108  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 98 08 26 02 a6 0b 34 05 b3 01 34 05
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
    # CPython 3.14, first line 607; 64 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 23 (to 56)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST_BORROW 3 (job)
    # 000014  GET_ITER
    # 000016  FOR_ITER 14 (to 48)
    # 000020  STORE_FAST 4 (part)
    # 000022  LOAD_FAST_BORROW 4 (part)
    # 000024  TO_BOOL
    # 000032  POP_JUMP_IF_TRUE 3 (to 42)
    # 000036  NOT_TAKEN
    # 000038  JUMP_BACKWARD 13 (to 16)
    # 000042  POP_TOP
    # 000044  JUMP_BACKWARD 21 (to 6)
    # 000048  END_FOR
    # 000050  POP_ITER
    # 000052  JUMP_BACKWARD 25 (to 6)
    # 000056  END_FOR
    # 000058  POP_ITER
    # 000060  LOAD_CONST 0 (None)
    # 000062  RETURN_VALUE
def match_no_continue(jobs, run, log):
    # FALLBACK code object 74; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.14, first line 614; 94 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 38 (to 86)
    # 000010  STORE_FAST 3 (job)
    # 000012  LOAD_FAST 3 (job)
    # 000014  COPY 1
    # 000016  LOAD_SMALL_INT 1
    # 000018  COMPARE_OP 88 (bool(==))
    # 000022  POP_JUMP_IF_FALSE 12 (to 50)
    # 000026  NOT_TAKEN
    # 000028  POP_TOP
    # 000030  LOAD_FAST_BORROW 1 (run)
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST_BORROW 3 (job)
    # 000036  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_BACKWARD 22 (to 6)
    # 000050  LOAD_SMALL_INT 2
    # 000052  COMPARE_OP 88 (bool(==))
    # 000056  POP_JUMP_IF_TRUE 3 (to 66)
    # 000060  NOT_TAKEN
    # 000062  JUMP_BACKWARD 30 (to 6)
    # 000066  LOAD_FAST_BORROW 2 (log)
    # 000068  PUSH_NULL
    # 000070  LOAD_FAST_BORROW 3 (job)
    # 000072  CALL 1
    # 000080  POP_TOP
    # 000082  JUMP_BACKWARD 40 (to 6)
    # 000086  END_FOR
    # 000088  POP_ITER
    # 000090  LOAD_CONST 1 (None)
    # 000092  RETURN_VALUE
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
