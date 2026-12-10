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
    try:
        if value:
            return 1
        return 2
    finally:
        cleanup(value)
def first_match(items, wanted):
    for item in items:
        if item == wanted:
            return True
    return False
def pick(items):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # 3.11 clones only the implicit return None as a loop exit
    ...
    # CPython 3.11, first line 56; 46 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 15 (to 38)
    # 000008  STORE_FAST 1 (item)
    # 000010  LOAD_FAST 1 (item)
    # 000012  POP_JUMP_FORWARD_IF_FALSE 11 (to 36)
    # 000014  LOAD_FAST 1 (item)
    # 000016  LOAD_CONST 1 (3)
    # 000018  COMPARE_OP 4 (>)
    # 000024  POP_JUMP_FORWARD_IF_FALSE 3 (to 32)
    # 000026  POP_TOP
    # 000028  LOAD_CONST 2 (1)
    # 000030  RETURN_VALUE
    # 000032  POP_TOP
    # 000034  JUMP_FORWARD 3 (to 42)
    # 000036  JUMP_BACKWARD 16 (to 6)
    # 000038  LOAD_CONST 3 (2)
    # 000040  RETURN_VALUE
    # 000042  LOAD_CONST 1 (3)
    # 000044  RETURN_VALUE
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
