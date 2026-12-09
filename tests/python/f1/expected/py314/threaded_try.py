# INCOMPLETE Python module; marked fallback bodies are not recovered source
def attempt(jobs, run):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # exception stacksize retains unproven optimizer history
    ...
    # CPython 3.14, first line 7; 80 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 4 (to 18)
    # 000010  STORE_FAST 2 (job)
    # 000012  NOP
    # 000014  JUMP_BACKWARD 6 (to 6)
    # 000018  END_FOR
    # 000020  POP_ITER
    # 000022  LOAD_CONST 0 (None)
    # 000024  RETURN_VALUE
    # 000026  PUSH_EXC_INFO
    # 000028  LOAD_GLOBAL 0 (KeyError)
    # 000038  CHECK_EXC_MATCH
    # 000040  POP_JUMP_IF_FALSE 13 (to 70)
    # 000044  NOT_TAKEN
    # 000046  POP_TOP
    # 000048  LOAD_FAST 1 (run)
    # 000050  PUSH_NULL
    # 000052  LOAD_FAST 2 (job)
    # 000054  CALL 1
    # 000062  POP_TOP
    # 000064  POP_EXCEPT
    # 000066  JUMP_BACKWARD 32 (to 6)
    # 000070  POP_TOP
    # 000072  RAISE_VARARGS 0
    # 000074  COPY 3
    # 000076  POP_EXCEPT
    # 000078  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 8d 13 25 05 a3 02 25 05
def keep_going(jobs, run, log):
    for job in jobs:
        try:
            run(job)
        except ValueError as error:
            log(error)
            continue
        else:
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
    # CPython 3.14, first line 40; 216 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 86 (to 182)
    # 000010  STORE_FAST 2 (job)
    # 000012  LOAD_FAST_BORROW 1 (ready)
    # 000014  PUSH_NULL
    # 000016  LOAD_FAST_BORROW 2 (job)
    # 000018  CALL 1
    # 000026  TO_BOOL
    # 000034  POP_JUMP_IF_TRUE 3 (to 44)
    # 000038  NOT_TAKEN
    # 000040  JUMP_BACKWARD 19 (to 6)
    # 000044  NOP
    # 000046  LOAD_FAST_BORROW 2 (job)
    # 000048  PUSH_NULL
    # 000050  CALL 0
    # 000058  STORE_FAST 3 (value)
    # 000060  LOAD_FAST_BORROW 3 (value)
    # 000062  TO_BOOL
    # 000070  POP_JUMP_IF_FALSE 52 (to 178)
    # 000074  NOT_TAKEN
    # 000076  LOAD_FAST_BORROW 2 (job)
    # 000078  LOAD_ATTR 0 (count)
    # 000098  TO_BOOL
    # 000106  POP_JUMP_IF_FALSE 28 (to 166)
    # 000110  NOT_TAKEN
    # 000112  LOAD_FAST_BORROW 2 (job)
    # 000114  COPY 1
    # 000116  LOAD_ATTR 0 (count)
    # 000136  LOAD_SMALL_INT 1
    # 000138  BINARY_OP 23 (-=)
    # 000150  SWAP 2
    # 000152  STORE_ATTR 0 (count)
    # 000162  JUMP_BACKWARD 80 (to 6)
    # 000166  LOAD_FAST_BORROW 2 (job)
    # 000168  LOAD_CONST 1 (True)
    # 000170  BUILD_TUPLE 2
    # 000172  SWAP 2
    # 000174  POP_TOP
    # 000176  RETURN_VALUE
    # 000178  JUMP_BACKWARD 88 (to 6)
    # 000182  END_FOR
    # 000184  POP_ITER
    # 000186  LOAD_CONST 3 (<marshal kind 14, count 2>)
    # 000188  RETURN_VALUE
    # 000190  PUSH_EXC_INFO
    # 000192  POP_TOP
    # 000194  LOAD_FAST 2 (job)
    # 000196  LOAD_CONST 2 (False)
    # 000198  BUILD_TUPLE 2
    # 000200  SWAP 2
    # 000202  POP_EXCEPT
    # 000204  SWAP 2
    # 000206  POP_TOP
    # 000208  RETURN_VALUE
    # 000210  COPY 3
    # 000212  POP_EXCEPT
    # 000214  RERAISE 1
    # exception table: 27 encoded bytes (validated)
    # exception bytes +0: 97 0e 41 1f 02 a6 11 41 1f 02 b8 19 41 1f 02 c1
    # exception bytes +16: 13 03 41 1f 02 c1 1f 06 41 29 05
def worker(queue, put):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 56; 150 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (queue)
    # 000006  LOAD_ATTR 1 (get + NULL|self)
    # 000026  CALL 0
    # 000034  STORE_FAST 2 (item)
    # 000036  LOAD_FAST_BORROW 2 (item)
    # 000038  POP_JUMP_IF_NOT_NONE 3 (to 48)
    # 000042  NOT_TAKEN
    # 000044  LOAD_CONST 1 (None)
    # 000046  RETURN_VALUE
    # 000048  NOP
    # 000050  LOAD_FAST_BORROW 2 (item)
    # 000052  PUSH_NULL
    # 000054  CALL 0
    # 000062  STORE_FAST 3 (result)
    # 000064  LOAD_FAST_BORROW 1 (put)
    # 000066  PUSH_NULL
    # 000068  LOAD_FAST_BORROW 3 (result)
    # 000070  CALL 1
    # 000078  POP_TOP
    # 000080  JUMP_BACKWARD 41 (to 2)
    # 000084  PUSH_EXC_INFO
    # 000086  LOAD_GLOBAL 2 (BaseException)
    # 000096  CHECK_EXC_MATCH
    # 000098  POP_JUMP_IF_FALSE 20 (to 142)
    # 000102  NOT_TAKEN
    # 000104  STORE_FAST 4 (error)
    # 000106  LOAD_FAST 1 (put)
    # 000108  PUSH_NULL
    # 000110  LOAD_FAST 4 (error)
    # 000112  CALL 1
    # 000120  POP_TOP
    # 000122  POP_EXCEPT
    # 000124  LOAD_CONST 1 (None)
    # 000126  STORE_FAST 4 (error)
    # 000128  DELETE_FAST 4 (error)
    # 000130  JUMP_BACKWARD 66 (to 2)
    # 000134  LOAD_CONST 1 (None)
    # 000136  STORE_FAST 4 (error)
    # 000138  DELETE_FAST 4 (error)
    # 000140  RERAISE 1
    # 000142  RERAISE 0
    # 000144  COPY 3
    # 000146  POP_EXCEPT
    # 000148  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 99 07 2a 00 aa 0b 41 08 03 b5 08 41 03 03 c1 03
    # exception bytes +16: 05 41 08 03
def drain(jobs, ready):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # bare-handler loop exit scheduling requires provenance
    ...
    # CPython 3.14, first line 69; 272 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 114 (to 238)
    # 000010  STORE_FAST 2 (job)
    # 000012  LOAD_FAST_BORROW 2 (job)
    # 000014  LOAD_ATTR 0 (mode)
    # 000034  TO_BOOL
    # 000042  POP_JUMP_IF_TRUE 52 (to 150)
    # 000046  NOT_TAKEN
    # 000048  LOAD_FAST_BORROW 2 (job)
    # 000050  LOAD_ATTR 2 (count)
    # 000070  TO_BOOL
    # 000078  POP_JUMP_IF_FALSE 28 (to 138)
    # 000082  NOT_TAKEN
    # 000084  LOAD_FAST_BORROW 2 (job)
    # 000086  COPY 1
    # 000088  LOAD_ATTR 2 (count)
    # 000108  LOAD_SMALL_INT 1
    # 000110  BINARY_OP 23 (-=)
    # 000122  SWAP 2
    # 000124  STORE_ATTR 1 (count)
    # 000134  JUMP_BACKWARD 66 (to 6)
    # 000138  LOAD_FAST_BORROW 2 (job)
    # 000140  LOAD_CONST 1 (True)
    # 000142  BUILD_TUPLE 2
    # 000144  SWAP 2
    # 000146  POP_TOP
    # 000148  RETURN_VALUE
    # 000150  NOP
    # 000152  LOAD_FAST_BORROW 1 (ready)
    # 000154  PUSH_NULL
    # 000156  LOAD_FAST_BORROW 2 (job)
    # 000158  CALL 1
    # 000166  TO_BOOL
    # 000174  POP_JUMP_IF_FALSE 28 (to 234)
    # 000178  NOT_TAKEN
    # 000180  LOAD_FAST_BORROW 2 (job)
    # 000182  COPY 1
    # 000184  LOAD_ATTR 2 (count)
    # 000204  LOAD_SMALL_INT 1
    # 000206  BINARY_OP 13 (+=)
    # 000218  SWAP 2
    # 000220  STORE_ATTR 1 (count)
    # 000230  JUMP_BACKWARD 114 (to 6)
    # 000234  JUMP_BACKWARD 116 (to 6)
    # 000238  END_FOR
    # 000240  POP_ITER
    # 000242  LOAD_CONST 3 (<marshal kind 14, count 2>)
    # 000244  RETURN_VALUE
    # 000246  PUSH_EXC_INFO
    # 000248  POP_TOP
    # 000250  LOAD_FAST 2 (job)
    # 000252  LOAD_CONST 2 (False)
    # 000254  BUILD_TUPLE 2
    # 000256  SWAP 2
    # 000258  POP_EXCEPT
    # 000260  SWAP 2
    # 000262  POP_TOP
    # 000264  RETURN_VALUE
    # 000266  COPY 3
    # 000268  POP_EXCEPT
    # 000270  RERAISE 1
    # exception table: 18 encoded bytes (validated)
    # exception bytes +0: c1 0c 0d 41 3b 02 c1 1a 19 41 3b 02 c1 3b 06 42
    # exception bytes +16: 05 05
