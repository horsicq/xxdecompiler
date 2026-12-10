# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K86 fixtures (compiled, decompiled and compared only, never executed): try/finally bodies whose last\x0astatement is a join of several entries, a try/except fused with its finally, literal returns in loops,\x0aconstants in match patterns and a filtered comprehension in a loop.'
def drain(queue, handle, log):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 8; 88 code bytes
    # 000000  SETUP_FINALLY 38 (to 78)
    # 000002  LOAD_FAST 0 (queue)
    # 000004  POP_JUMP_IF_FALSE 25 (to 50)
    # 000006  LOAD_FAST 0 (queue)
    # 000008  LOAD_METHOD 0 (pop)
    # 000010  CALL_METHOD 0
    # 000012  STORE_FAST 3 (item)
    # 000014  LOAD_FAST 3 (item)
    # 000016  LOAD_CONST 0 (None)
    # 000018  IS_OP 0
    # 000020  POP_JUMP_IF_FALSE 12 (to 24)
    # 000022  JUMP_FORWARD 20 (to 64)
    # 000024  LOAD_FAST 1 (handle)
    # 000026  LOAD_FAST 3 (item)
    # 000028  CALL_FUNCTION 1
    # 000030  POP_TOP
    # 000032  LOAD_FAST 0 (queue)
    # 000034  POP_JUMP_IF_TRUE 3 (to 6)
    # 000036  POP_BLOCK
    # 000038  LOAD_FAST 2 (log)
    # 000040  LOAD_CONST 1 (drained)
    # 000042  CALL_FUNCTION 1
    # 000044  POP_TOP
    # 000046  LOAD_CONST 0 (None)
    # 000048  RETURN_VALUE
    # 000050  POP_BLOCK
    # 000052  LOAD_FAST 2 (log)
    # 000054  LOAD_CONST 1 (drained)
    # 000056  CALL_FUNCTION 1
    # 000058  POP_TOP
    # 000060  LOAD_CONST 0 (None)
    # 000062  RETURN_VALUE
    # 000064  POP_BLOCK
    # 000066  LOAD_FAST 2 (log)
    # 000068  LOAD_CONST 1 (drained)
    # 000070  CALL_FUNCTION 1
    # 000072  POP_TOP
    # 000074  LOAD_CONST 0 (None)
    # 000076  RETURN_VALUE
    # 000078  LOAD_FAST 2 (log)
    # 000080  LOAD_CONST 1 (drained)
    # 000082  CALL_FUNCTION 1
    # 000084  POP_TOP
    # 000086  RERAISE 0
def two_exits(first, second, log):
    try:
        if first:
            log('first')
        else:
            if second:
                log('second')
                return None
            return None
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
    try:
        if value:
            return 1
    finally:
        cleanup(value)
    return 2
def first_match(items, wanted):
    for item in items:
        if item == wanted:
            return True
    return False
def pick(items):
    for item in items:
        if item:
            if item > 3:
                return 1
            return 3
    return 2
def classify(command):
    match command:
        case ['go', 0]:
            return 'stay'
        case ['go', 1]:
            return 'step'
        case _:
            return 'unknown'
def run_ready(jobs, run):
    for job in jobs:
        if [part for part in job if part]:
            run(job)
    return None
def count_small(values):
    total = 0
    for value in values:
        if value < 16:
            total += 1
    return total
