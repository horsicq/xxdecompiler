# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K86 fixtures (compiled, decompiled and compared only, never executed): try/finally bodies whose last\x0astatement is a join of several entries, a try/except fused with its finally, literal returns in loops,\x0aconstants in match patterns and a filtered comprehension in a loop.'
def drain(queue, handle, log):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.13, first line 8; 136 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (queue)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 37 (to 92)
    # 000018  LOAD_FAST 0 (queue)
    # 000020  LOAD_ATTR 1 (pop + NULL|self)
    # 000040  CALL 0
    # 000048  STORE_FAST 3 (item)
    # 000050  LOAD_FAST 3 (item)
    # 000052  POP_JUMP_IF_NOT_NONE 1 (to 58)
    # 000056  JUMP_FORWARD 17 (to 92)
    # 000058  LOAD_FAST 1 (handle)
    # 000060  PUSH_NULL
    # 000062  LOAD_FAST 3 (item)
    # 000064  CALL 1
    # 000072  POP_TOP
    # 000074  LOAD_FAST 0 (queue)
    # 000076  TO_BOOL
    # 000084  POP_JUMP_IF_FALSE 2 (to 92)
    # 000088  JUMP_BACKWARD 37 (to 18)
    # 000092  LOAD_FAST 2 (log)
    # 000094  PUSH_NULL
    # 000096  LOAD_CONST 1 (drained)
    # 000098  CALL 1
    # 000106  POP_TOP
    # 000108  RETURN_CONST 0 (None)
    # 000110  PUSH_EXC_INFO
    # 000112  LOAD_FAST 2 (log)
    # 000114  PUSH_NULL
    # 000116  LOAD_CONST 1 (drained)
    # 000118  CALL 1
    # 000126  POP_TOP
    # 000128  RERAISE 0
    # 000130  COPY 3
    # 000132  POP_EXCEPT
    # 000134  RERAISE 1
    # exception table: 9 encoded bytes (validated)
    # exception bytes +0: 82 2a 37 00 b7 0a 41 01 03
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
