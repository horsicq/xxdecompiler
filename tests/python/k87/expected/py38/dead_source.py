# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K87 fixture: statements behind a loop that never ends (compile only).'
def serve(queue):
    while True:
        try:
            queue.pop()
        except IndexError:
            queue.clear()
    print('stopped')
    return None
def watch(lock, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.8, first line 15; 40 code bytes
    # 000000  LOAD_FAST 0 (lock) | 000002  SETUP_WITH 16 (to 20) | 000004  POP_TOP | 000006  LOAD_FAST 1 (log) | 000008  LOAD_METHOD 0 (append) | 000010  LOAD_CONST 1 (1) | 000012  CALL_METHOD 1 | 000014  POP_TOP | 000016  POP_BLOCK | 000018  BEGIN_FINALLY | 000020  WITH_CLEANUP_START | 000022  WITH_CLEANUP_FINISH | 000024  END_FINALLY | 000026  JUMP_ABSOLUTE 0 (to 0) | 000028  LOAD_FAST 1 (log) | 000030  LOAD_METHOD 1 (clear) | 000032  CALL_METHOD 0 | 000034  POP_TOP | 000036  LOAD_CONST 0 (None) | 000038  RETURN_VALUE | 
def drain(items, log):
    while True:
        for item in items:
            log.append(item)
    log.append(None)
    return log
def classify(value, log):
    if value == 1:
        log.append('one')
    elif value == 2:
        log.append('two')
    else:
        log.append('other')
    return log
def first_line(lines, log):
    while True:
        line = lines.pop()
        if line:
            log.append(line)
    log.clear()
    return None
