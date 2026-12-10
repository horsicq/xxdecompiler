# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K87: try statements with a bare handler as the body of while and for\x0aloops, and a for loop whose try suite breaks from an else arm. Compile only.'
def poll(queue, log):
    while True:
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
    while True:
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
    # CPython 3.8, first line 34; 76 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 56 (to 62) | 000006  STORE_FAST 2 (item) | 000008  SETUP_FINALLY 28 (to 38) | 000010  LOAD_FAST 2 (item) | 000012  LOAD_ATTR 0 (valid) | 000014  POP_JUMP_IF_FALSE 28 (to 28) | 000016  LOAD_FAST 1 (log) | 000018  LOAD_METHOD 1 (append) | 000020  LOAD_FAST 2 (item) | 000022  CALL_METHOD 1 | 000024  POP_TOP | 000026  JUMP_FORWARD 6 (to 34) | 000028  POP_BLOCK | 000030  POP_TOP | 000032  JUMP_ABSOLUTE 62 (to 62) | 000034  POP_BLOCK | 000036  JUMP_ABSOLUTE 4 (to 4) | 000038  POP_TOP | 000040  POP_TOP | 000042  POP_TOP | 000044  LOAD_FAST 1 (log) | 000046  LOAD_METHOD 1 (append) | 000048  LOAD_CONST 0 (None) | 000050  CALL_METHOD 1 | 000052  POP_TOP | 000054  POP_EXCEPT | 000056  JUMP_ABSOLUTE 4 (to 4) | 000058  END_FINALLY | 000060  JUMP_ABSOLUTE 4 (to 4) | 000062  LOAD_FAST 1 (log) | 000064  LOAD_METHOD 1 (append) | 000066  LOAD_FAST 0 (items) | 000068  CALL_METHOD 1 | 000070  POP_TOP | 000072  LOAD_CONST 0 (None) | 000074  RETURN_VALUE | 
def scan_named(items, log):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.8, first line 46; 78 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 68 (to 74) | 000006  STORE_FAST 2 (item) | 000008  SETUP_FINALLY 40 (to 50) | 000010  LOAD_FAST 2 (item) | 000012  LOAD_ATTR 0 (valid) | 000014  POP_JUMP_IF_FALSE 40 (to 40) | 000016  LOAD_FAST 1 (log) | 000018  LOAD_METHOD 1 (append) | 000020  LOAD_FAST 2 (item) | 000022  LOAD_ATTR 2 (name) | 000024  CALL_METHOD 1 | 000026  POP_TOP | 000028  LOAD_FAST 1 (log) | 000030  LOAD_METHOD 1 (append) | 000032  LOAD_FAST 2 (item) | 000034  CALL_METHOD 1 | 000036  POP_TOP | 000038  JUMP_FORWARD 6 (to 46) | 000040  POP_BLOCK | 000042  POP_TOP | 000044  JUMP_ABSOLUTE 74 (to 74) | 000046  POP_BLOCK | 000048  JUMP_ABSOLUTE 4 (to 4) | 000050  POP_TOP | 000052  POP_TOP | 000054  POP_TOP | 000056  LOAD_FAST 1 (log) | 000058  LOAD_METHOD 1 (append) | 000060  LOAD_CONST 0 (None) | 000062  CALL_METHOD 1 | 000064  POP_TOP | 000066  POP_EXCEPT | 000068  JUMP_ABSOLUTE 4 (to 4) | 000070  END_FINALLY | 000072  JUMP_ABSOLUTE 4 (to 4) | 000074  LOAD_FAST 1 (log) | 000076  RETURN_VALUE | 
def retry(ready, attempt):
    while ready:
        try:
            ready = attempt(3)
        except:
            ready = False
    return 9
