# INCOMPLETE Python module; marked fallback bodies are not recovered source
def attempt(jobs, run):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # exception stacksize retains unproven optimizer history
    ...
    # CPython 3.12, first line 7; 68 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 3 (to 16)
    # 000010  STORE_FAST 2 (job)
    # 000012  NOP
    # 000014  JUMP_BACKWARD 5 (to 6)
    # 000016  END_FOR
    # 000018  RETURN_CONST 0 (None)
    # 000020  PUSH_EXC_INFO
    # 000022  LOAD_GLOBAL 0 (KeyError)
    # 000032  CHECK_EXC_MATCH
    # 000034  POP_JUMP_IF_FALSE 11 (to 58)
    # 000036  POP_TOP
    # 000038  PUSH_NULL
    # 000040  LOAD_FAST 1 (run)
    # 000042  LOAD_FAST 2 (job)
    # 000044  CALL 1
    # 000052  POP_TOP
    # 000054  POP_EXCEPT
    # 000056  JUMP_BACKWARD 26 (to 6)
    # 000058  POP_TOP
    # 000060  RAISE_VARARGS 0
    # 000062  COPY 3
    # 000064  POP_EXCEPT
    # 000066  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 8a 11 1f 05 9d 02 1f 05
def keep_going(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except ValueError as error:
            log(error)
            continue
        log(job)
def settle(jobs, run, log):
    for job in jobs:
        if not job:
            continue
        if log:
            continue
        try:
            run(job)
        except AttributeError:
            pass
        else:
            log(job)
        continue
def classify(jobs, ready):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # bare-handler loop exit scheduling requires provenance
    ...
    # CPython 3.12, first line 40; 162 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 61 (to 132)
    # 000010  STORE_FAST 2 (job)
    # 000012  PUSH_NULL
    # 000014  LOAD_FAST 1 (ready)
    # 000016  LOAD_FAST 2 (job)
    # 000018  CALL 1
    # 000026  POP_JUMP_IF_TRUE 1 (to 30)
    # 000028  JUMP_BACKWARD 12 (to 6)
    # 000030  NOP
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST 2 (job)
    # 000036  CALL 0
    # 000044  STORE_FAST 3 (value)
    # 000046  LOAD_FAST 3 (value)
    # 000048  POP_JUMP_IF_FALSE 40 (to 130)
    # 000050  LOAD_FAST 2 (job)
    # 000052  LOAD_ATTR 0 (count)
    # 000072  POP_JUMP_IF_FALSE 22 (to 118)
    # 000074  LOAD_FAST 2 (job)
    # 000076  COPY 1
    # 000078  LOAD_ATTR 0 (count)
    # 000098  LOAD_CONST 1 (1)
    # 000100  BINARY_OP 23 (-=)
    # 000104  SWAP 2
    # 000106  STORE_ATTR 0 (count)
    # 000116  JUMP_FORWARD 6 (to 130)
    # 000118  LOAD_FAST 2 (job)
    # 000120  LOAD_CONST 2 (True)
    # 000122  BUILD_TUPLE 2
    # 000124  SWAP 2
    # 000126  POP_TOP
    # 000128  RETURN_VALUE
    # 000130  JUMP_BACKWARD 63 (to 6)
    # 000132  END_FOR
    # 000134  RETURN_CONST 4 (<marshal kind 14, count 2>)
    # 000136  PUSH_EXC_INFO
    # 000138  POP_TOP
    # 000140  LOAD_FAST 2 (job)
    # 000142  LOAD_CONST 3 (False)
    # 000144  BUILD_TUPLE 2
    # 000146  SWAP 2
    # 000148  POP_EXCEPT
    # 000150  SWAP 2
    # 000152  POP_TOP
    # 000154  RETURN_VALUE
    # 000156  COPY 3
    # 000158  POP_EXCEPT
    # 000160  RERAISE 1
    # exception table: 11 encoded bytes (validated)
    # exception bytes +0: 90 2e 41 04 02 c1 04 06 41 0e 05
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
    # bare-handler loop exit scheduling requires provenance
    ...
    # CPython 3.12, first line 69; 208 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 84 (to 178)
    # 000010  STORE_FAST 2 (job)
    # 000012  LOAD_FAST 2 (job)
    # 000014  LOAD_ATTR 0 (mode)
    # 000034  POP_JUMP_IF_TRUE 40 (to 116)
    # 000036  LOAD_FAST 2 (job)
    # 000038  LOAD_ATTR 2 (count)
    # 000058  POP_JUMP_IF_FALSE 22 (to 104)
    # 000060  LOAD_FAST 2 (job)
    # 000062  COPY 1
    # 000064  LOAD_ATTR 2 (count)
    # 000084  LOAD_CONST 1 (1)
    # 000086  BINARY_OP 23 (-=)
    # 000090  SWAP 2
    # 000092  STORE_ATTR 1 (count)
    # 000102  JUMP_BACKWARD 49 (to 6)
    # 000104  LOAD_FAST 2 (job)
    # 000106  LOAD_CONST 2 (True)
    # 000108  BUILD_TUPLE 2
    # 000110  SWAP 2
    # 000112  POP_TOP
    # 000114  RETURN_VALUE
    # 000116  NOP
    # 000118  PUSH_NULL
    # 000120  LOAD_FAST 1 (ready)
    # 000122  LOAD_FAST 2 (job)
    # 000124  CALL 1
    # 000132  POP_JUMP_IF_FALSE 21 (to 176)
    # 000134  LOAD_FAST 2 (job)
    # 000136  COPY 1
    # 000138  LOAD_ATTR 2 (count)
    # 000158  LOAD_CONST 1 (1)
    # 000160  BINARY_OP 13 (+=)
    # 000164  SWAP 2
    # 000166  STORE_ATTR 1 (count)
    # 000176  JUMP_BACKWARD 86 (to 6)
    # 000178  END_FOR
    # 000180  RETURN_CONST 4 (<marshal kind 14, count 2>)
    # 000182  PUSH_EXC_INFO
    # 000184  POP_TOP
    # 000186  LOAD_FAST 2 (job)
    # 000188  LOAD_CONST 3 (False)
    # 000190  BUILD_TUPLE 2
    # 000192  SWAP 2
    # 000194  POP_EXCEPT
    # 000196  SWAP 2
    # 000198  POP_TOP
    # 000200  RETURN_VALUE
    # 000202  COPY 3
    # 000204  POP_EXCEPT
    # 000206  RERAISE 1
    # exception table: 11 encoded bytes (validated)
    # exception bytes +0: bb 1d 41 1b 02 c1 1b 06 41 25 05
