# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K86 fixtures (compiled, decompiled and compared only, never executed): try/finally bodies whose last\x0astatement is a join of several entries, a try/except fused with its finally, literal returns in loops,\x0aconstants in match patterns and a filtered comprehension in a loop.'
def drain(queue, handle, log):
    try:
        while queue:
            item = queue.pop()
            if item is None:
                break
            handle(item)
    finally:
        log('drained')
def two_exits(first, second, log):
    try:
        if first:
            log('first')
        elif second:
            log('second')
    finally:
        log('done')
def guarded_quit(conn, closed):
    try:
        code, text = conn.command('QUIT')
        if code != 221:
            raise closed(code, text)
    except closed:
        pass
    finally:
        conn.close()
def settle(value, cleanup):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # finally suite crosses an unprotected effectful continuation
    ...
    # CPython 3.14, first line 40; 90 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (value)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 12 (to 42)
    # 000018  NOT_TAKEN
    # 000020  NOP
    # 000022  LOAD_FAST_BORROW 1 (cleanup)
    # 000024  PUSH_NULL
    # 000026  LOAD_FAST_BORROW 0 (value)
    # 000028  CALL 1
    # 000036  POP_TOP
    # 000038  LOAD_SMALL_INT 1
    # 000040  RETURN_VALUE
    # 000042  NOP
    # 000044  LOAD_FAST_BORROW 1 (cleanup)
    # 000046  PUSH_NULL
    # 000048  LOAD_FAST_BORROW 0 (value)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  LOAD_SMALL_INT 2
    # 000062  RETURN_VALUE
    # 000064  PUSH_EXC_INFO
    # 000066  LOAD_FAST 1 (cleanup)
    # 000068  PUSH_NULL
    # 000070  LOAD_FAST 0 (value)
    # 000072  CALL 1
    # 000080  POP_TOP
    # 000082  RERAISE 0
    # 000084  COPY 3
    # 000086  POP_EXCEPT
    # 000088  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 82 07 20 00 a0 0a 2a 03
def first_match(items, wanted):
    for item in items:
        if not item == wanted:
            continue
        return True
    return False
def pick(items):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: terminal/stack layout
    ...
    # CPython 3.14, first line 56; 66 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 24 (to 58)
    # 000010  STORE_FAST 1 (item)
    # 000012  LOAD_FAST_BORROW 1 (item)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_TRUE 3 (to 32)
    # 000026  NOT_TAKEN
    # 000028  JUMP_BACKWARD 13 (to 6)
    # 000032  LOAD_FAST_BORROW 1 (item)
    # 000034  LOAD_SMALL_INT 3
    # 000036  COMPARE_OP 148 (bool(>))
    # 000040  POP_JUMP_IF_FALSE 4 (to 52)
    # 000044  NOT_TAKEN
    # 000046  POP_TOP
    # 000048  LOAD_SMALL_INT 1
    # 000050  RETURN_VALUE
    # 000052  POP_TOP
    # 000054  LOAD_SMALL_INT 3
    # 000056  RETURN_VALUE
    # 000058  END_FOR
    # 000060  POP_ITER
    # 000062  LOAD_SMALL_INT 2
    # 000064  RETURN_VALUE
def classify(command):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # match pattern leaves unconsumed pattern values
    ...
    # CPython 3.14, first line 67; 126 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (command)
    # 000004  COPY 1
    # 000006  MATCH_SEQUENCE
    # 000008  POP_JUMP_IF_FALSE 25 (to 62)
    # 000012  NOT_TAKEN
    # 000014  GET_LEN
    # 000016  LOAD_SMALL_INT 2
    # 000018  COMPARE_OP 72 (==)
    # 000022  POP_JUMP_IF_FALSE 18 (to 62)
    # 000026  NOT_TAKEN
    # 000028  UNPACK_SEQUENCE 2
    # 000032  LOAD_CONST 1 (go)
    # 000034  COMPARE_OP 88 (bool(==))
    # 000038  POP_JUMP_IF_FALSE 10 (to 62)
    # 000042  NOT_TAKEN
    # 000044  LOAD_SMALL_INT 0
    # 000046  COMPARE_OP 88 (bool(==))
    # 000050  POP_JUMP_IF_FALSE 5 (to 64)
    # 000054  NOT_TAKEN
    # 000056  POP_TOP
    # 000058  LOAD_CONST 2 (stay)
    # 000060  RETURN_VALUE
    # 000062  POP_TOP
    # 000064  MATCH_SEQUENCE
    # 000066  POP_JUMP_IF_FALSE 24 (to 118)
    # 000070  NOT_TAKEN
    # 000072  GET_LEN
    # 000074  LOAD_SMALL_INT 2
    # 000076  COMPARE_OP 72 (==)
    # 000080  POP_JUMP_IF_FALSE 17 (to 118)
    # 000084  NOT_TAKEN
    # 000086  UNPACK_SEQUENCE 2
    # 000090  LOAD_CONST 1 (go)
    # 000092  COMPARE_OP 88 (bool(==))
    # 000096  POP_JUMP_IF_FALSE 9 (to 118)
    # 000100  NOT_TAKEN
    # 000102  LOAD_SMALL_INT 1
    # 000104  COMPARE_OP 88 (bool(==))
    # 000108  POP_JUMP_IF_FALSE 4 (to 120)
    # 000112  NOT_TAKEN
    # 000114  LOAD_CONST 3 (step)
    # 000116  RETURN_VALUE
    # 000118  POP_TOP
    # 000120  NOP
    # 000122  LOAD_CONST 4 (unknown)
    # 000124  RETURN_VALUE
def run_ready(jobs, run):
    for job in jobs:
        if not [part for part in job if part]:
            continue
        run(job)
    return None
def count_small(values):
    total = 0
    for value in values:
        if not value < 16:
            continue
        total += 1
    return total
