# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K86 fixtures (compiled, decompiled and compared only, never executed): try/finally bodies whose last\x0astatement is a join of several entries, a try/except fused with its finally, literal returns in loops,\x0aconstants in match patterns and a filtered comprehension in a loop.'
def drain(queue, handle, log):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.12, first line 8; 112 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (queue)
    # 000006  POP_JUMP_IF_FALSE 30 (to 68)
    # 000008  LOAD_FAST 0 (queue)
    # 000010  LOAD_ATTR 1 (NULL|self + pop)
    # 000030  CALL 0
    # 000038  STORE_FAST 3 (item)
    # 000040  LOAD_FAST 3 (item)
    # 000042  POP_JUMP_IF_NOT_NONE 1 (to 46)
    # 000044  JUMP_FORWARD 11 (to 68)
    # 000046  PUSH_NULL
    # 000048  LOAD_FAST 1 (handle)
    # 000050  LOAD_FAST 3 (item)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  LOAD_FAST 0 (queue)
    # 000064  POP_JUMP_IF_FALSE 1 (to 68)
    # 000066  JUMP_BACKWARD 30 (to 8)
    # 000068  PUSH_NULL
    # 000070  LOAD_FAST 2 (log)
    # 000072  LOAD_CONST 1 (drained)
    # 000074  CALL 1
    # 000082  POP_TOP
    # 000084  RETURN_CONST 0 (None)
    # 000086  PUSH_EXC_INFO
    # 000088  PUSH_NULL
    # 000090  LOAD_FAST 2 (log)
    # 000092  LOAD_CONST 1 (drained)
    # 000094  CALL 1
    # 000102  POP_TOP
    # 000104  RERAISE 0
    # 000106  COPY 3
    # 000108  POP_EXCEPT
    # 000110  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 82 1f 2b 00 ab 0a 35 03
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
    try:
        if value:
            return 1
        return 2
    finally:
        cleanup(value)
def first_match(items, wanted):
    for item in items:
        if not item == wanted:
            continue
        return True
    return False
def pick(items):
    for item in items:
        if not item:
            continue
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
