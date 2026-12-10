# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K87: try statements with a bare handler as the body of while and for\x0aloops, and a for loop whose try suite breaks from an else arm. Compile only.'
def poll(queue, log):
    while 1:
        try:
            log.append(queue.get())
        except:
            log.append(None)
def poll_until(queue, log):
    while queue.alive:
        try:
            if queue.ready:
                log.append(queue.get())
        except:
            log.append(None)
    log.append(queue)
    return None
def poll_forever(queue, log):
    while 1:
        try:
            log.append(queue.get())
        except:
            log.append(None)
    log.append(queue)
    return None
def scan(items, log):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.6, first line 34; 76 code bytes
    # 000000  SETUP_LOOP 60 (to 62) | 000002  LOAD_FAST 0 (items) | 000004  GET_ITER | 000006  FOR_ITER 52 (to 60) | 000008  STORE_FAST 2 (item) | 000010  SETUP_EXCEPT 24 (to 36) | 000012  LOAD_FAST 2 (item) | 000014  LOAD_ATTR 0 (valid) | 000016  POP_JUMP_IF_FALSE 30 (to 30) | 000018  LOAD_FAST 1 (log) | 000020  LOAD_ATTR 1 (append) | 000022  LOAD_FAST 2 (item) | 000024  CALL_FUNCTION 1 | 000026  POP_TOP | 000028  JUMP_FORWARD 2 (to 32) | 000030  BREAK_LOOP | 000032  POP_BLOCK | 000034  JUMP_ABSOLUTE 6 (to 6) | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_TOP | 000042  LOAD_FAST 1 (log) | 000044  LOAD_ATTR 1 (append) | 000046  LOAD_CONST 0 (None) | 000048  CALL_FUNCTION 1 | 000050  POP_TOP | 000052  POP_EXCEPT | 000054  JUMP_ABSOLUTE 6 (to 6) | 000056  END_FINALLY | 000058  JUMP_ABSOLUTE 6 (to 6) | 000060  POP_BLOCK | 000062  LOAD_FAST 1 (log) | 000064  LOAD_ATTR 1 (append) | 000066  LOAD_FAST 0 (items) | 000068  CALL_FUNCTION 1 | 000070  POP_TOP | 000072  LOAD_CONST 0 (None) | 000074  RETURN_VALUE | 
def scan_named(items, log):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.6, first line 46; 78 code bytes
    # 000000  SETUP_LOOP 72 (to 74) | 000002  LOAD_FAST 0 (items) | 000004  GET_ITER | 000006  FOR_ITER 64 (to 72) | 000008  STORE_FAST 2 (item) | 000010  SETUP_EXCEPT 36 (to 48) | 000012  LOAD_FAST 2 (item) | 000014  LOAD_ATTR 0 (valid) | 000016  POP_JUMP_IF_FALSE 42 (to 42) | 000018  LOAD_FAST 1 (log) | 000020  LOAD_ATTR 1 (append) | 000022  LOAD_FAST 2 (item) | 000024  LOAD_ATTR 2 (name) | 000026  CALL_FUNCTION 1 | 000028  POP_TOP | 000030  LOAD_FAST 1 (log) | 000032  LOAD_ATTR 1 (append) | 000034  LOAD_FAST 2 (item) | 000036  CALL_FUNCTION 1 | 000038  POP_TOP | 000040  JUMP_FORWARD 2 (to 44) | 000042  BREAK_LOOP | 000044  POP_BLOCK | 000046  JUMP_ABSOLUTE 6 (to 6) | 000048  POP_TOP | 000050  POP_TOP | 000052  POP_TOP | 000054  LOAD_FAST 1 (log) | 000056  LOAD_ATTR 1 (append) | 000058  LOAD_CONST 0 (None) | 000060  CALL_FUNCTION 1 | 000062  POP_TOP | 000064  POP_EXCEPT | 000066  JUMP_ABSOLUTE 6 (to 6) | 000068  END_FINALLY | 000070  JUMP_ABSOLUTE 6 (to 6) | 000072  POP_BLOCK | 000074  LOAD_FAST 1 (log) | 000076  RETURN_VALUE | 
def retry(ready, attempt):
    while ready:
        try:
            ready = attempt(3)
        except:
            ready = False
    return 9
