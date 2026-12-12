# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K97 fixture: a try statement whose suite is a `while True:` loop.'
def serve(server):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy handler header or cleanup is not proven
    ...
    # CPython 3.10, first line 6; 42 code bytes
    # 000000  SETUP_FINALLY 6 (to 14)
    # 000002  NOP
    # 000004  LOAD_FAST 0 (server)
    # 000006  LOAD_METHOD 0 (handle)
    # 000008  CALL_METHOD 0
    # 000010  POP_TOP
    # 000012  JUMP_ABSOLUTE 2 (to 4)
    # 000014  DUP_TOP
    # 000016  LOAD_GLOBAL 1 (KeyboardInterrupt)
    # 000018  JUMP_IF_NOT_EXC_MATCH 20 (to 40)
    # 000020  POP_TOP
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  LOAD_FAST 0 (server)
    # 000028  LOAD_METHOD 2 (close)
    # 000030  CALL_METHOD 0
    # 000032  POP_TOP
    # 000034  POP_EXCEPT
    # 000036  LOAD_CONST 0 (None)
    # 000038  RETURN_VALUE
    # 000040  RERAISE 0
def read_all(stream, out):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 14; 54 code bytes
    # 000000  SETUP_FINALLY 16 (to 34)
    # 000002  NOP
    # 000004  LOAD_FAST 0 (stream)
    # 000006  LOAD_METHOD 0 (readline)
    # 000008  CALL_METHOD 0
    # 000010  STORE_FAST 2 (line)
    # 000012  LOAD_FAST 2 (line)
    # 000014  POP_JUMP_IF_TRUE 11 (to 22)
    # 000016  POP_BLOCK
    # 000018  LOAD_FAST 1 (out)
    # 000020  RETURN_VALUE
    # 000022  LOAD_FAST 1 (out)
    # 000024  LOAD_METHOD 1 (append)
    # 000026  LOAD_FAST 2 (line)
    # 000028  CALL_METHOD 1
    # 000030  POP_TOP
    # 000032  JUMP_ABSOLUTE 2 (to 4)
    # 000034  DUP_TOP
    # 000036  LOAD_GLOBAL 2 (EOFError)
    # 000038  JUMP_IF_NOT_EXC_MATCH 26 (to 52)
    # 000040  POP_TOP
    # 000042  POP_TOP
    # 000044  POP_TOP
    # 000046  POP_EXCEPT
    # 000048  LOAD_FAST 1 (out)
    # 000050  RETURN_VALUE
    # 000052  RERAISE 0
def follow(log):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.10, first line 26; 34 code bytes
    # 000000  SETUP_FINALLY 11 (to 24)
    # 000002  NOP
    # 000004  LOAD_FAST 0 (log)
    # 000006  LOAD_METHOD 0 (next)
    # 000008  CALL_METHOD 0
    # 000010  STORE_FAST 1 (entry)
    # 000012  LOAD_FAST 0 (log)
    # 000014  LOAD_METHOD 1 (show)
    # 000016  LOAD_FAST 1 (entry)
    # 000018  CALL_METHOD 1
    # 000020  POP_TOP
    # 000022  JUMP_ABSOLUTE 2 (to 4)
    # 000024  LOAD_FAST 0 (log)
    # 000026  LOAD_METHOD 2 (close)
    # 000028  CALL_METHOD 0
    # 000030  POP_TOP
    # 000032  RERAISE 0
def poll(device):
    device.open()
    try:
        while True:
            if device.ready():
                return device.value()
            device.wait()
    except TimeoutError:
        return None
