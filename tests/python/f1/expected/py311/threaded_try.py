# INCOMPLETE Python module; marked fallback bodies are not recovered source
def attempt(jobs, run):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # exception stacksize retains unproven optimizer history
    ...
    # CPython 3.11, first line 7; 74 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 31 (to 70)
    # 000008  STORE_FAST 2 (job)
    # 000010  NOP
    # 000012  JUMP_BACKWARD 4 (to 6)
    # 000014  PUSH_EXC_INFO
    # 000016  LOAD_GLOBAL 0 (KeyError)
    # 000028  CHECK_EXC_MATCH
    # 000030  POP_JUMP_FORWARD_IF_FALSE 14 (to 60)
    # 000032  POP_TOP
    # 000034  PUSH_NULL
    # 000036  LOAD_FAST 1 (run)
    # 000038  LOAD_FAST 2 (job)
    # 000040  PRECALL 1
    # 000044  CALL 1
    # 000054  POP_TOP
    # 000056  POP_EXCEPT
    # 000058  JUMP_BACKWARD 27 (to 6)
    # 000060  POP_TOP
    # 000062  RAISE_VARARGS 0
    # 000064  COPY 3
    # 000066  POP_EXCEPT
    # 000068  RERAISE 1
    # 000070  LOAD_CONST 0 (None)
    # 000072  RETURN_VALUE
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 87 15 20 05 9e 02 20 05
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
        if job and not log:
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
    # CPython 3.11, first line 40; 152 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 70 (to 148)
    # 000008  STORE_FAST 2 (job)
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 1 (ready)
    # 000014  LOAD_FAST 2 (job)
    # 000016  PRECALL 1
    # 000020  CALL 1
    # 000030  POP_JUMP_FORWARD_IF_TRUE 1 (to 34)
    # 000032  JUMP_BACKWARD 14 (to 6)
    # 000034  NOP
    # 000036  PUSH_NULL
    # 000038  LOAD_FAST 2 (job)
    # 000040  PRECALL 0
    # 000044  CALL 0
    # 000054  STORE_FAST 3 (value)
    # 000056  LOAD_FAST 3 (value)
    # 000058  POP_JUMP_FORWARD_IF_FALSE 30 (to 120)
    # 000060  LOAD_FAST 2 (job)
    # 000062  LOAD_ATTR 0 (count)
    # 000072  POP_JUMP_FORWARD_IF_FALSE 17 (to 108)
    # 000074  LOAD_FAST 2 (job)
    # 000076  COPY 1
    # 000078  LOAD_ATTR 0 (count)
    # 000088  LOAD_CONST 1 (1)
    # 000090  BINARY_OP 23 (-=)
    # 000094  SWAP 2
    # 000096  STORE_ATTR 0 (count)
    # 000106  JUMP_FORWARD 6 (to 120)
    # 000108  LOAD_FAST 2 (job)
    # 000110  LOAD_CONST 2 (True)
    # 000112  BUILD_TUPLE 2
    # 000114  SWAP 2
    # 000116  POP_TOP
    # 000118  RETURN_VALUE
    # 000120  JUMP_BACKWARD 58 (to 6)
    # 000122  PUSH_EXC_INFO
    # 000124  POP_TOP
    # 000126  LOAD_FAST 2 (job)
    # 000128  LOAD_CONST 3 (False)
    # 000130  BUILD_TUPLE 2
    # 000132  SWAP 2
    # 000134  POP_EXCEPT
    # 000136  SWAP 2
    # 000138  POP_TOP
    # 000140  RETURN_VALUE
    # 000142  COPY 3
    # 000144  POP_EXCEPT
    # 000146  RERAISE 1
    # 000148  LOAD_CONST 4 (<marshal kind 14, count 2>)
    # 000150  RETURN_VALUE
    # exception table: 9 encoded bytes (validated)
    # exception bytes +0: 92 27 3d 02 bd 06 41 07 05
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
    # CPython 3.11, first line 69; 172 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 80 (to 168)
    # 000008  STORE_FAST 2 (job)
    # 000010  LOAD_FAST 2 (job)
    # 000012  LOAD_ATTR 0 (mode)
    # 000022  POP_JUMP_FORWARD_IF_TRUE 30 (to 84)
    # 000024  LOAD_FAST 2 (job)
    # 000026  LOAD_ATTR 1 (count)
    # 000036  POP_JUMP_FORWARD_IF_FALSE 17 (to 72)
    # 000038  LOAD_FAST 2 (job)
    # 000040  COPY 1
    # 000042  LOAD_ATTR 1 (count)
    # 000052  LOAD_CONST 1 (1)
    # 000054  BINARY_OP 23 (-=)
    # 000058  SWAP 2
    # 000060  STORE_ATTR 1 (count)
    # 000070  JUMP_BACKWARD 33 (to 6)
    # 000072  LOAD_FAST 2 (job)
    # 000074  LOAD_CONST 2 (True)
    # 000076  BUILD_TUPLE 2
    # 000078  SWAP 2
    # 000080  POP_TOP
    # 000082  RETURN_VALUE
    # 000084  NOP
    # 000086  PUSH_NULL
    # 000088  LOAD_FAST 1 (ready)
    # 000090  LOAD_FAST 2 (job)
    # 000092  PRECALL 1
    # 000096  CALL 1
    # 000106  POP_JUMP_FORWARD_IF_FALSE 16 (to 140)
    # 000108  LOAD_FAST 2 (job)
    # 000110  COPY 1
    # 000112  LOAD_ATTR 1 (count)
    # 000122  LOAD_CONST 1 (1)
    # 000124  BINARY_OP 13 (+=)
    # 000128  SWAP 2
    # 000130  STORE_ATTR 1 (count)
    # 000140  JUMP_BACKWARD 68 (to 6)
    # 000142  PUSH_EXC_INFO
    # 000144  POP_TOP
    # 000146  LOAD_FAST 2 (job)
    # 000148  LOAD_CONST 3 (False)
    # 000150  BUILD_TUPLE 2
    # 000152  SWAP 2
    # 000154  POP_EXCEPT
    # 000156  SWAP 2
    # 000158  POP_TOP
    # 000160  RETURN_VALUE
    # 000162  COPY 3
    # 000164  POP_EXCEPT
    # 000166  RERAISE 1
    # 000168  LOAD_CONST 4 (<marshal kind 14, count 2>)
    # 000170  RETURN_VALUE
    # exception table: 11 encoded bytes (validated)
    # exception bytes +0: ab 1b 41 07 02 c1 07 06 41 11 05
