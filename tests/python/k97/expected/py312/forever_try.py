# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K97 fixture: a try statement whose suite is a `while True:` loop.'
def serve(server):
    try:
        while True:
            server.handle()
    except KeyboardInterrupt:
        server.close()
        return None
def read_all(stream, out):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.12, first line 14; 116 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (stream)
    # 000008  LOAD_ATTR 1 (NULL|self + readline)
    # 000028  CALL 0
    # 000036  STORE_FAST 2 (line)
    # 000038  LOAD_FAST 2 (line)
    # 000040  POP_JUMP_IF_TRUE 3 (to 48)
    # 000042  NOP
    # 000044  LOAD_FAST 1 (out)
    # 000046  RETURN_VALUE
    # 000048  LOAD_FAST 1 (out)
    # 000050  LOAD_ATTR 3 (NULL|self + append)
    # 000070  LOAD_FAST 2 (line)
    # 000072  CALL 1
    # 000080  POP_TOP
    # 000082  JUMP_BACKWARD 39 (to 6)
    # 000084  PUSH_EXC_INFO
    # 000086  LOAD_GLOBAL 4 (EOFError)
    # 000096  CHECK_EXC_MATCH
    # 000098  POP_JUMP_IF_FALSE 4 (to 108)
    # 000100  POP_TOP
    # 000102  POP_EXCEPT
    # 000104  LOAD_FAST 1 (out)
    # 000106  RETURN_VALUE
    # 000108  RERAISE 0
    # 000110  COPY 3
    # 000112  POP_EXCEPT
    # 000114  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 13 2a 00 98 12 2a 00 aa 09 37 03 b6 01 37 03
def follow(log):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.12, first line 26; 116 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (log)
    # 000008  LOAD_ATTR 1 (NULL|self + next)
    # 000028  CALL 0
    # 000036  STORE_FAST 1 (entry)
    # 000038  LOAD_FAST 0 (log)
    # 000040  LOAD_ATTR 3 (NULL|self + show)
    # 000060  LOAD_FAST 1 (entry)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  JUMP_BACKWARD 34 (to 6)
    # 000074  PUSH_EXC_INFO
    # 000076  LOAD_FAST 0 (log)
    # 000078  LOAD_ATTR 5 (NULL|self + close)
    # 000098  CALL 0
    # 000106  POP_TOP
    # 000108  RERAISE 0
    # 000110  COPY 3
    # 000112  POP_EXCEPT
    # 000114  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 82 23 25 00 a5 12 37 03
def poll(device):
    device.open()
    try:
        while True:
            if device.ready():
                return device.value()
            device.wait()
    except TimeoutError:
        return None
