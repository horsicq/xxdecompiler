# INCOMPLETE Python module; marked fallback bodies are not recovered source
def attempt(jobs, run):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable instructions require metadata/dead-code recovery
    ...
    # CPython 3.10, first line 7; 50 code bytes
    # 000000  LOAD_FAST 0 (jobs)
    # 000002  GET_ITER
    # 000004  FOR_ITER 20 (to 46)
    # 000006  STORE_FAST 2 (job)
    # 000008  SETUP_FINALLY 2 (to 14)
    # 000010  POP_BLOCK
    # 000012  JUMP_ABSOLUTE 2 (to 4)
    # 000014  DUP_TOP
    # 000016  LOAD_GLOBAL 0 (KeyError)
    # 000018  JUMP_IF_NOT_EXC_MATCH 19 (to 38)
    # 000020  POP_TOP
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  LOAD_FAST 1 (run)
    # 000028  LOAD_FAST 2 (job)
    # 000030  CALL_FUNCTION 1
    # 000032  POP_TOP
    # 000034  POP_EXCEPT
    # 000036  JUMP_ABSOLUTE 2 (to 4)
    # 000038  POP_TOP
    # 000040  POP_TOP
    # 000042  POP_TOP
    # 000044  RAISE_VARARGS 0
    # 000046  LOAD_CONST 0 (None)
    # 000048  RETURN_VALUE
def keep_going(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except ValueError as error:
            log(error)
            continue
        log(job)
    return None
def settle(jobs, run, log):
    for job in jobs:
        if job and not log:
            try:
                run(job)
            except AttributeError:
                pass
            else:
                log(job)
            continue
    return None
def classify(jobs, ready):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 40; 96 code bytes
    # 000000  LOAD_FAST 0 (jobs)
    # 000002  GET_ITER
    # 000004  FOR_ITER 43 (to 92)
    # 000006  STORE_FAST 2 (job)
    # 000008  LOAD_FAST 1 (ready)
    # 000010  LOAD_FAST 2 (job)
    # 000012  CALL_FUNCTION 1
    # 000014  POP_JUMP_IF_TRUE 9 (to 18)
    # 000016  JUMP_ABSOLUTE 2 (to 4)
    # 000018  SETUP_FINALLY 25 (to 70)
    # 000020  LOAD_FAST 2 (job)
    # 000022  CALL_FUNCTION 0
    # 000024  STORE_FAST 3 (value)
    # 000026  LOAD_FAST 3 (value)
    # 000028  POP_JUMP_IF_FALSE 33 (to 66)
    # 000030  LOAD_FAST 2 (job)
    # 000032  LOAD_ATTR 0 (count)
    # 000034  POP_JUMP_IF_FALSE 26 (to 52)
    # 000036  LOAD_FAST 2 (job)
    # 000038  DUP_TOP
    # 000040  LOAD_ATTR 0 (count)
    # 000042  LOAD_CONST 1 (1)
    # 000044  INPLACE_SUBTRACT
    # 000046  ROT_TWO
    # 000048  STORE_ATTR 0 (count)
    # 000050  JUMP_FORWARD 7 (to 66)
    # 000052  LOAD_FAST 2 (job)
    # 000054  LOAD_CONST 2 (True)
    # 000056  BUILD_TUPLE 2
    # 000058  POP_BLOCK
    # 000060  ROT_TWO
    # 000062  POP_TOP
    # 000064  RETURN_VALUE
    # 000066  POP_BLOCK
    # 000068  JUMP_ABSOLUTE 2 (to 4)
    # 000070  POP_TOP
    # 000072  POP_TOP
    # 000074  POP_TOP
    # 000076  LOAD_FAST 2 (job)
    # 000078  LOAD_CONST 3 (False)
    # 000080  BUILD_TUPLE 2
    # 000082  ROT_FOUR
    # 000084  POP_EXCEPT
    # 000086  ROT_TWO
    # 000088  POP_TOP
    # 000090  RETURN_VALUE
    # 000092  LOAD_CONST 4 (<marshal kind 14, count 2>)
    # 000094  RETURN_VALUE
def worker(queue, put):
    while True:
        item = queue.get()
        if item is None:
            return None
        try:
            result = item()
        except BaseException as error:
            put(error)
        else:
            put(result)
def drain(jobs, ready):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # legacy bare-handler loop boundary is not proven
    ...
    # CPython 3.10, first line 69; 102 code bytes
    # 000000  LOAD_FAST 0 (jobs)
    # 000002  GET_ITER
    # 000004  FOR_ITER 46 (to 98)
    # 000006  STORE_FAST 2 (job)
    # 000008  LOAD_FAST 2 (job)
    # 000010  LOAD_ATTR 0 (mode)
    # 000012  POP_JUMP_IF_TRUE 24 (to 48)
    # 000014  LOAD_FAST 2 (job)
    # 000016  LOAD_ATTR 1 (count)
    # 000018  POP_JUMP_IF_FALSE 18 (to 36)
    # 000020  LOAD_FAST 2 (job)
    # 000022  DUP_TOP
    # 000024  LOAD_ATTR 1 (count)
    # 000026  LOAD_CONST 1 (1)
    # 000028  INPLACE_SUBTRACT
    # 000030  ROT_TWO
    # 000032  STORE_ATTR 1 (count)
    # 000034  JUMP_ABSOLUTE 2 (to 4)
    # 000036  LOAD_FAST 2 (job)
    # 000038  LOAD_CONST 2 (True)
    # 000040  BUILD_TUPLE 2
    # 000042  ROT_TWO
    # 000044  POP_TOP
    # 000046  RETURN_VALUE
    # 000048  SETUP_FINALLY 13 (to 76)
    # 000050  LOAD_FAST 1 (ready)
    # 000052  LOAD_FAST 2 (job)
    # 000054  CALL_FUNCTION 1
    # 000056  POP_JUMP_IF_FALSE 36 (to 72)
    # 000058  LOAD_FAST 2 (job)
    # 000060  DUP_TOP
    # 000062  LOAD_ATTR 1 (count)
    # 000064  LOAD_CONST 1 (1)
    # 000066  INPLACE_ADD
    # 000068  ROT_TWO
    # 000070  STORE_ATTR 1 (count)
    # 000072  POP_BLOCK
    # 000074  JUMP_ABSOLUTE 2 (to 4)
    # 000076  POP_TOP
    # 000078  POP_TOP
    # 000080  POP_TOP
    # 000082  LOAD_FAST 2 (job)
    # 000084  LOAD_CONST 3 (False)
    # 000086  BUILD_TUPLE 2
    # 000088  ROT_FOUR
    # 000090  POP_EXCEPT
    # 000092  ROT_TWO
    # 000094  POP_TOP
    # 000096  RETURN_VALUE
    # 000098  LOAD_CONST 4 (<marshal kind 14, count 2>)
    # 000100  RETURN_VALUE
