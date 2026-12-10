# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K87: with statements whose suite returns a constant or raises before\x0astatements behind the with, and a with statement inside a try statement with\x0aa bare handler. Compile only.'
def first_size(stream, log):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.11, first line 8; 104 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (stream)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  NOP
    # 000010  LOAD_CONST 0 (None)
    # 000012  LOAD_CONST 0 (None)
    # 000014  LOAD_CONST 0 (None)
    # 000016  PRECALL 2
    # 000020  CALL 2
    # 000030  POP_TOP
    # 000032  LOAD_CONST 1 (4)
    # 000034  RETURN_VALUE
    # 000036  PUSH_EXC_INFO
    # 000038  WITH_EXCEPT_START
    # 000040  POP_JUMP_FORWARD_IF_TRUE 4 (to 50)
    # 000042  RERAISE 2
    # 000044  COPY 3
    # 000046  POP_EXCEPT
    # 000048  RERAISE 1
    # 000050  POP_TOP
    # 000052  POP_EXCEPT
    # 000054  POP_TOP
    # 000056  POP_TOP
    # 000058  LOAD_FAST 1 (log)
    # 000060  LOAD_METHOD 0 (append)
    # 000082  LOAD_FAST 0 (stream)
    # 000084  PRECALL 1
    # 000088  CALL 1
    # 000098  POP_TOP
    # 000100  LOAD_CONST 0 (None)
    # 000102  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 02 12 03 92 04 16 07 99 01 16 07
def first_name(stream, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.11, first line 14; 144 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (stream)
    # 000004  BEFORE_WITH
    # 000006  STORE_FAST 2 (handle)
    # 000008  LOAD_FAST 2 (handle)
    # 000010  LOAD_METHOD 0 (check)
    # 000032  PRECALL 0
    # 000036  CALL 0
    # 000046  POP_TOP
    # 000048  NOP
    # 000050  LOAD_CONST 0 (None)
    # 000052  LOAD_CONST 0 (None)
    # 000054  LOAD_CONST 0 (None)
    # 000056  PRECALL 2
    # 000060  CALL 2
    # 000070  POP_TOP
    # 000072  LOAD_CONST 1 (name)
    # 000074  RETURN_VALUE
    # 000076  PUSH_EXC_INFO
    # 000078  WITH_EXCEPT_START
    # 000080  POP_JUMP_FORWARD_IF_TRUE 4 (to 90)
    # 000082  RERAISE 2
    # 000084  COPY 3
    # 000086  POP_EXCEPT
    # 000088  RERAISE 1
    # 000090  POP_TOP
    # 000092  POP_EXCEPT
    # 000094  POP_TOP
    # 000096  POP_TOP
    # 000098  LOAD_FAST 1 (log)
    # 000100  LOAD_METHOD 1 (append)
    # 000122  LOAD_FAST 0 (stream)
    # 000124  PRECALL 1
    # 000128  CALL 1
    # 000138  POP_TOP
    # 000140  LOAD_CONST 0 (None)
    # 000142  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 16 26 03 a6 04 2a 07 ad 01 2a 07
def refuse(stream, log):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.11, first line 22; 106 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (stream)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  LOAD_GLOBAL 1 (NULL + ValueError)
    # 000020  LOAD_FAST 0 (stream)
    # 000022  PRECALL 1
    # 000026  CALL 1
    # 000036  RAISE_VARARGS 1
    # 000038  PUSH_EXC_INFO
    # 000040  WITH_EXCEPT_START
    # 000042  POP_JUMP_FORWARD_IF_TRUE 4 (to 52)
    # 000044  RERAISE 2
    # 000046  COPY 3
    # 000048  POP_EXCEPT
    # 000050  RERAISE 1
    # 000052  POP_TOP
    # 000054  POP_EXCEPT
    # 000056  POP_TOP
    # 000058  POP_TOP
    # 000060  LOAD_FAST 1 (log)
    # 000062  LOAD_METHOD 1 (append)
    # 000084  LOAD_FAST 0 (stream)
    # 000086  PRECALL 1
    # 000090  CALL 1
    # 000100  POP_TOP
    # 000102  LOAD_CONST 0 (None)
    # 000104  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 10 13 03 93 04 17 07 9a 01 17 07
def refuse_named(stream, log):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.11, first line 28; 146 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (stream)
    # 000004  BEFORE_WITH
    # 000006  STORE_FAST 2 (handle)
    # 000008  LOAD_FAST 2 (handle)
    # 000010  LOAD_METHOD 0 (check)
    # 000032  PRECALL 0
    # 000036  CALL 0
    # 000046  POP_TOP
    # 000048  LOAD_GLOBAL 3 (NULL + ValueError)
    # 000060  LOAD_FAST 2 (handle)
    # 000062  PRECALL 1
    # 000066  CALL 1
    # 000076  RAISE_VARARGS 1
    # 000078  PUSH_EXC_INFO
    # 000080  WITH_EXCEPT_START
    # 000082  POP_JUMP_FORWARD_IF_TRUE 4 (to 92)
    # 000084  RERAISE 2
    # 000086  COPY 3
    # 000088  POP_EXCEPT
    # 000090  RERAISE 1
    # 000092  POP_TOP
    # 000094  POP_EXCEPT
    # 000096  POP_TOP
    # 000098  POP_TOP
    # 000100  LOAD_FAST 1 (log)
    # 000102  LOAD_METHOD 2 (append)
    # 000124  LOAD_FAST 0 (stream)
    # 000126  PRECALL 1
    # 000130  CALL 1
    # 000140  POP_TOP
    # 000142  LOAD_FAST 1 (log)
    # 000144  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 24 27 03 a7 04 2b 07 ae 01 2b 07
def guarded(stream, log):
    try:
        with stream:
            log.append(stream)
    except:
        log.append(None)
    log.append(log)
def guarded_named(stream, log):
    try:
        with stream as handle:
            handle.read()
            log.append(handle)
    except:
        log.append(None)
        return log
    return None
