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
            pass
        finally:
            log(job)
def call_pass_finally(jobs, run, log):
    for job in jobs:
        try:
            run(job)
            pass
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
    # CPython 3.14, first line 68; 104 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 30 (to 70)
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
    # 000046  NOP
    # 000048  LOAD_FAST_BORROW 2 (log)
    # 000050  PUSH_NULL
    # 000052  LOAD_FAST_BORROW 3 (job)
    # 000054  CALL 1
    # 000062  POP_TOP
    # 000064  POP_TOP
    # 000066  LOAD_CONST 0 (None)
    # 000068  RETURN_VALUE
    # 000070  END_FOR
    # 000072  POP_ITER
    # 000074  LOAD_CONST 0 (None)
    # 000076  RETURN_VALUE
    # 000078  PUSH_EXC_INFO
    # 000080  LOAD_FAST 2 (log)
    # 000082  PUSH_NULL
    # 000084  LOAD_FAST 3 (job)
    # 000086  CALL 1
    # 000094  POP_TOP
    # 000096  RERAISE 0
    # 000098  COPY 3
    # 000100  POP_EXCEPT
    # 000102  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 10 27 02 a7 0a 31 05
def plain_finally(jobs, run, log):
    for job in jobs:
        try:
            if job:
                run(job)
        finally:
            log(job)
def pass_in_finally(jobs, run, log):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.14, first line 87; 104 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 29 (to 68)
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
    # 000046  NOP
    # 000048  LOAD_FAST_BORROW 2 (log)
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
    # 000078  NOP
    # 000080  LOAD_FAST 2 (log)
    # 000082  PUSH_NULL
    # 000084  LOAD_FAST 3 (job)
    # 000086  CALL 1
    # 000094  POP_TOP
    # 000096  RERAISE 0
    # 000098  COPY 3
    # 000100  POP_EXCEPT
    # 000102  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 10 26 02 a6 0b 31 05
def no_loop_pass_finally(job, run, log):
    try:
        if job:
            run(job)
        pass
    finally:
        log(job)
def nested_raise(load, note):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.14, first line 106; 128 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_CONST 0 (True)
    # 000004  STORE_GLOBAL 0 (flag)
    # 000006  NOP
    # 000008  LOAD_SMALL_INT 0
    # 000010  LOAD_CONST 1 (<marshal kind 14, count 1>)
    # 000012  IMPORT_NAME 1 (zlib)
    # 000014  IMPORT_FROM 2 (decompress)
    # 000016  STORE_FAST 2 (decompress)
    # 000018  POP_TOP
    # 000020  NOP
    # 000022  LOAD_CONST 4 (False)
    # 000024  STORE_GLOBAL 0 (flag)
    # 000026  LOAD_FAST 1 (note)
    # 000028  PUSH_NULL
    # 000030  LOAD_CONST 5 (ok)
    # 000032  CALL 1
    # 000040  POP_TOP
    # 000042  LOAD_FAST 2 (decompress)
    # 000044  RETURN_VALUE
    # 000046  PUSH_EXC_INFO
    # 000048  LOAD_GLOBAL 6 (Exception)
    # 000058  CHECK_EXC_MATCH
    # 000060  POP_JUMP_IF_FALSE 21 (to 106)
    # 000064  NOT_TAKEN
    # 000066  POP_TOP
    # 000068  LOAD_FAST 1 (note)
    # 000070  PUSH_NULL
    # 000072  LOAD_CONST 2 (unavailable)
    # 000074  CALL 1
    # 000082  POP_TOP
    # 000084  LOAD_GLOBAL 9 (ValueError + NULL)
    # 000094  LOAD_CONST 3 (no)
    # 000096  CALL 1
    # 000104  RAISE_VARARGS 1
    # 000106  RERAISE 0
    # 000108  COPY 3
    # 000110  POP_EXCEPT
    # 000112  RERAISE 1
    # 000114  PUSH_EXC_INFO
    # 000116  LOAD_CONST 4 (False)
    # 000118  STORE_GLOBAL 0 (flag)
    # 000120  RERAISE 0
    # 000122  COPY 3
    # 000124  POP_EXCEPT
    # 000126  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 84 06 17 00 97 1f 36 03 b6 03 39 00 b9 04 3d 03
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
