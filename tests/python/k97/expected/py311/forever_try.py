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
    try:
        while True:
            line = stream.readline()
            if not line:
                break
            out.append(line)
    except EOFError:
        pass
    return out
def follow(log):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.11, first line 26; 140 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (log)
    # 000008  LOAD_METHOD 0 (next)
    # 000030  PRECALL 0
    # 000034  CALL 0
    # 000044  STORE_FAST 1 (entry)
    # 000046  LOAD_FAST 0 (log)
    # 000048  LOAD_METHOD 1 (show)
    # 000070  LOAD_FAST 1 (entry)
    # 000072  PRECALL 1
    # 000076  CALL 1
    # 000086  POP_TOP
    # 000088  JUMP_BACKWARD 42 (to 6)
    # 000090  PUSH_EXC_INFO
    # 000092  LOAD_FAST 0 (log)
    # 000094  LOAD_METHOD 2 (close)
    # 000116  PRECALL 0
    # 000120  CALL 0
    # 000130  POP_TOP
    # 000132  RERAISE 0
    # 000134  COPY 3
    # 000136  POP_EXCEPT
    # 000138  RERAISE 1
    # exception table: 9 encoded bytes (validated)
    # exception bytes +0: 82 2b 2d 00 ad 16 41 03 03
def poll(device):
    device.open()
    try:
        while True:
            if device.ready():
                return device.value()
            device.wait()
    except TimeoutError:
        return None
