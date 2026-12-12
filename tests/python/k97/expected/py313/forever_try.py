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
    # CPython 3.13, first line 14; 130 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (stream)
    # 000008  LOAD_ATTR 1 (readline + NULL|self)
    # 000028  CALL 0
    # 000036  STORE_FAST 2 (line)
    # 000038  LOAD_FAST 2 (line)
    # 000040  TO_BOOL
    # 000048  POP_JUMP_IF_TRUE 3 (to 58)
    # 000052  NOP
    # 000054  LOAD_FAST 1 (out)
    # 000056  RETURN_VALUE
    # 000058  LOAD_FAST 1 (out)
    # 000060  LOAD_ATTR 3 (append + NULL|self)
    # 000080  LOAD_FAST 2 (line)
    # 000082  CALL 1
    # 000090  POP_TOP
    # 000092  JUMP_BACKWARD 45 (to 6)
    # 000096  PUSH_EXC_INFO
    # 000098  LOAD_GLOBAL 4 (EOFError)
    # 000108  CHECK_EXC_MATCH
    # 000110  POP_JUMP_IF_FALSE 4 (to 122)
    # 000114  POP_TOP
    # 000116  POP_EXCEPT
    # 000118  LOAD_FAST 1 (out)
    # 000120  RETURN_VALUE
    # 000122  RERAISE 0
    # 000124  COPY 3
    # 000126  POP_EXCEPT
    # 000128  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 18 30 00 9d 13 30 00 b0 0a 3e 03 bd 01 3e 03
def follow(log):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.13, first line 26; 118 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (log)
    # 000008  LOAD_ATTR 1 (next + NULL|self)
    # 000028  CALL 0
    # 000036  STORE_FAST 1 (entry)
    # 000038  LOAD_FAST 0 (log)
    # 000040  LOAD_ATTR 3 (show + NULL|self)
    # 000060  LOAD_FAST 1 (entry)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  JUMP_BACKWARD 35 (to 6)
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_FAST 0 (log)
    # 000080  LOAD_ATTR 5 (close + NULL|self)
    # 000100  CALL 0
    # 000108  POP_TOP
    # 000110  RERAISE 0
    # 000112  COPY 3
    # 000114  POP_EXCEPT
    # 000116  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 82 24 26 00 a6 12 38 03
def poll(device):
    device.open()
    try:
        while True:
            if device.ready():
                return device.value()
            device.wait()
    except TimeoutError:
        return None
