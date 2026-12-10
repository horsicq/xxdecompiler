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
def poll_forever(queue, log):
    while True:
        try:
            log.append(queue.get())
        except:
            log.append(None)
def scan(items, log):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 34; 166 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 35 (to 80)
    # 000010  STORE_FAST 2 (item)
    # 000012  NOP
    # 000014  LOAD_FAST 2 (item)
    # 000016  LOAD_ATTR 0 (valid)
    # 000036  POP_JUMP_IF_FALSE 18 (to 74)
    # 000038  LOAD_FAST 1 (log)
    # 000040  LOAD_ATTR 3 (NULL|self + append)
    # 000060  LOAD_FAST 2 (item)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  JUMP_FORWARD 2 (to 78)
    # 000074  POP_TOP
    # 000076  JUMP_FORWARD 2 (to 82)
    # 000078  JUMP_BACKWARD 37 (to 6)
    # 000080  END_FOR
    # 000082  LOAD_FAST 1 (log)
    # 000084  LOAD_ATTR 3 (NULL|self + append)
    # 000104  LOAD_FAST 0 (items)
    # 000106  CALL 1
    # 000114  POP_TOP
    # 000116  RETURN_CONST 0 (None)
    # 000118  PUSH_EXC_INFO
    # 000120  POP_TOP
    # 000122  LOAD_FAST 1 (log)
    # 000124  LOAD_ATTR 3 (NULL|self + append)
    # 000144  LOAD_CONST 0 (None)
    # 000146  CALL 1
    # 000154  POP_TOP
    # 000156  POP_EXCEPT
    # 000158  JUMP_BACKWARD 77 (to 6)
    # 000160  COPY 3
    # 000162  POP_EXCEPT
    # 000164  RERAISE 1
    # exception table: 9 encoded bytes (validated)
    # exception bytes +0: 87 1e 3b 02 bb 13 41 10 05
def scan_named(items, log):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 46; 190 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 63 (to 136)
    # 000010  STORE_FAST 2 (item)
    # 000012  NOP
    # 000014  LOAD_FAST 2 (item)
    # 000016  LOAD_ATTR 0 (valid)
    # 000036  POP_JUMP_IF_FALSE 45 (to 128)
    # 000038  LOAD_FAST 1 (log)
    # 000040  LOAD_ATTR 3 (NULL|self + append)
    # 000060  LOAD_FAST 2 (item)
    # 000062  LOAD_ATTR 4 (name)
    # 000082  CALL 1
    # 000090  POP_TOP
    # 000092  LOAD_FAST 1 (log)
    # 000094  LOAD_ATTR 3 (NULL|self + append)
    # 000114  LOAD_FAST 2 (item)
    # 000116  CALL 1
    # 000124  POP_TOP
    # 000126  JUMP_FORWARD 3 (to 134)
    # 000128  POP_TOP
    # 000130  LOAD_FAST 1 (log)
    # 000132  RETURN_VALUE
    # 000134  JUMP_BACKWARD 65 (to 6)
    # 000136  END_FOR
    # 000138  LOAD_FAST 1 (log)
    # 000140  RETURN_VALUE
    # 000142  PUSH_EXC_INFO
    # 000144  POP_TOP
    # 000146  LOAD_FAST 1 (log)
    # 000148  LOAD_ATTR 3 (NULL|self + append)
    # 000168  LOAD_CONST 0 (None)
    # 000170  CALL 1
    # 000178  POP_TOP
    # 000180  POP_EXCEPT
    # 000182  JUMP_BACKWARD 89 (to 6)
    # 000184  COPY 3
    # 000186  POP_EXCEPT
    # 000188  RERAISE 1
    # exception table: 11 encoded bytes (validated)
    # exception bytes +0: 87 39 41 07 02 c1 07 13 41 1c 05
def retry(ready, attempt):
    while ready:
        try:
            ready = attempt(3)
        except:
            ready = False
    return 9
