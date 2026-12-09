# INCOMPLETE Python module; marked fallback bodies are not recovered source
def attempt(jobs, run):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # exception stacksize retains unproven optimizer history
    ...
    # CPython 3.13, first line 7; 76 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 4 (to 18)
    # 000010  STORE_FAST 2 (job)
    # 000012  NOP
    # 000014  JUMP_BACKWARD 6 (to 6)
    # 000018  END_FOR
    # 000020  POP_TOP
    # 000022  RETURN_CONST 0 (None)
    # 000024  PUSH_EXC_INFO
    # 000026  LOAD_GLOBAL 0 (KeyError)
    # 000036  CHECK_EXC_MATCH
    # 000038  POP_JUMP_IF_FALSE 12 (to 66)
    # 000042  POP_TOP
    # 000044  LOAD_FAST 1 (run)
    # 000046  PUSH_NULL
    # 000048  LOAD_FAST 2 (job)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  POP_EXCEPT
    # 000062  JUMP_BACKWARD 30 (to 6)
    # 000066  POP_TOP
    # 000068  RAISE_VARARGS 0
    # 000070  COPY 3
    # 000072  POP_EXCEPT
    # 000074  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 8c 12 23 05 a1 02 23 05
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
    # CPython 3.13, first line 40; 200 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 79 (to 168)
    # 000010  STORE_FAST 2 (job)
    # 000012  LOAD_FAST 1 (ready)
    # 000014  PUSH_NULL
    # 000016  LOAD_FAST 2 (job)
    # 000018  CALL 1
    # 000026  TO_BOOL
    # 000034  POP_JUMP_IF_TRUE 2 (to 42)
    # 000038  JUMP_BACKWARD 18 (to 6)
    # 000042  NOP
    # 000044  LOAD_FAST 2 (job)
    # 000046  PUSH_NULL
    # 000048  CALL 0
    # 000056  STORE_FAST 3 (value)
    # 000058  LOAD_FAST 3 (value)
    # 000060  TO_BOOL
    # 000068  POP_JUMP_IF_FALSE 46 (to 164)
    # 000072  LOAD_FAST 2 (job)
    # 000074  LOAD_ATTR 0 (count)
    # 000094  TO_BOOL
    # 000102  POP_JUMP_IF_FALSE 23 (to 152)
    # 000106  LOAD_FAST 2 (job)
    # 000108  COPY 1
    # 000110  LOAD_ATTR 0 (count)
    # 000130  LOAD_CONST 1 (1)
    # 000132  BINARY_OP 23 (-=)
    # 000136  SWAP 2
    # 000138  STORE_ATTR 0 (count)
    # 000148  JUMP_BACKWARD 73 (to 6)
    # 000152  LOAD_FAST 2 (job)
    # 000154  LOAD_CONST 2 (True)
    # 000156  BUILD_TUPLE 2
    # 000158  SWAP 2
    # 000160  POP_TOP
    # 000162  RETURN_VALUE
    # 000164  JUMP_BACKWARD 81 (to 6)
    # 000168  END_FOR
    # 000170  POP_TOP
    # 000172  RETURN_CONST 4 (<marshal kind 14, count 2>)
    # 000174  PUSH_EXC_INFO
    # 000176  POP_TOP
    # 000178  LOAD_FAST 2 (job)
    # 000180  LOAD_CONST 3 (False)
    # 000182  BUILD_TUPLE 2
    # 000184  SWAP 2
    # 000186  POP_EXCEPT
    # 000188  SWAP 2
    # 000190  POP_TOP
    # 000192  RETURN_VALUE
    # 000194  COPY 3
    # 000196  POP_EXCEPT
    # 000198  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 96 34 41 17 02 c1 0c 03 41 17 02 c1 17 06 41 21
    # exception bytes +16: 05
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
    # CPython 3.13, first line 69; 248 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 103 (to 216)
    # 000010  STORE_FAST 2 (job)
    # 000012  LOAD_FAST 2 (job)
    # 000014  LOAD_ATTR 0 (mode)
    # 000034  TO_BOOL
    # 000042  POP_JUMP_IF_TRUE 46 (to 138)
    # 000046  LOAD_FAST 2 (job)
    # 000048  LOAD_ATTR 2 (count)
    # 000068  TO_BOOL
    # 000076  POP_JUMP_IF_FALSE 23 (to 126)
    # 000080  LOAD_FAST 2 (job)
    # 000082  COPY 1
    # 000084  LOAD_ATTR 2 (count)
    # 000104  LOAD_CONST 1 (1)
    # 000106  BINARY_OP 23 (-=)
    # 000110  SWAP 2
    # 000112  STORE_ATTR 1 (count)
    # 000122  JUMP_BACKWARD 60 (to 6)
    # 000126  LOAD_FAST 2 (job)
    # 000128  LOAD_CONST 2 (True)
    # 000130  BUILD_TUPLE 2
    # 000132  SWAP 2
    # 000134  POP_TOP
    # 000136  RETURN_VALUE
    # 000138  NOP
    # 000140  LOAD_FAST 1 (ready)
    # 000142  PUSH_NULL
    # 000144  LOAD_FAST 2 (job)
    # 000146  CALL 1
    # 000154  TO_BOOL
    # 000162  POP_JUMP_IF_FALSE 23 (to 212)
    # 000166  LOAD_FAST 2 (job)
    # 000168  COPY 1
    # 000170  LOAD_ATTR 2 (count)
    # 000190  LOAD_CONST 1 (1)
    # 000192  BINARY_OP 13 (+=)
    # 000196  SWAP 2
    # 000198  STORE_ATTR 1 (count)
    # 000208  JUMP_BACKWARD 103 (to 6)
    # 000212  JUMP_BACKWARD 105 (to 6)
    # 000216  END_FOR
    # 000218  POP_TOP
    # 000220  RETURN_CONST 4 (<marshal kind 14, count 2>)
    # 000222  PUSH_EXC_INFO
    # 000224  POP_TOP
    # 000226  LOAD_FAST 2 (job)
    # 000228  LOAD_CONST 3 (False)
    # 000230  BUILD_TUPLE 2
    # 000232  SWAP 2
    # 000234  POP_EXCEPT
    # 000236  SWAP 2
    # 000238  POP_TOP
    # 000240  RETURN_VALUE
    # 000242  COPY 3
    # 000244  POP_EXCEPT
    # 000246  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: c1 06 22 41 2f 02 c1 2f 06 41 39 05
