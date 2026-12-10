# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K87: with statements whose suite returns a constant or raises before\x0astatements behind the with, and a with statement inside a try statement with\x0aa bare handler. Compile only.'
def first_size(stream, log):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.12, first line 8; 88 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (stream)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  NOP
    # 000010  LOAD_CONST 0 (None)
    # 000012  LOAD_CONST 0 (None)
    # 000014  LOAD_CONST 0 (None)
    # 000016  CALL 2
    # 000024  POP_TOP
    # 000026  RETURN_CONST 1 (4)
    # 000028  PUSH_EXC_INFO
    # 000030  WITH_EXCEPT_START
    # 000032  POP_JUMP_IF_TRUE 1 (to 36)
    # 000034  RERAISE 2
    # 000036  POP_TOP
    # 000038  POP_EXCEPT
    # 000040  POP_TOP
    # 000042  POP_TOP
    # 000044  JUMP_FORWARD 3 (to 52)
    # 000046  COPY 3
    # 000048  POP_EXCEPT
    # 000050  RERAISE 1
    # 000052  LOAD_FAST 1 (log)
    # 000054  LOAD_ATTR 1 (NULL|self + append)
    # 000074  LOAD_FAST 0 (stream)
    # 000076  CALL 1
    # 000084  POP_TOP
    # 000086  RETURN_CONST 0 (None)
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 83 02 0e 03 8e 05 17 07
def first_name(stream, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.12, first line 14; 120 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (stream)
    # 000004  BEFORE_WITH
    # 000006  STORE_FAST 2 (handle)
    # 000008  LOAD_FAST 2 (handle)
    # 000010  LOAD_ATTR 1 (NULL|self + check)
    # 000030  CALL 0
    # 000038  POP_TOP
    # 000040  NOP
    # 000042  LOAD_CONST 0 (None)
    # 000044  LOAD_CONST 0 (None)
    # 000046  LOAD_CONST 0 (None)
    # 000048  CALL 2
    # 000056  POP_TOP
    # 000058  RETURN_CONST 1 (name)
    # 000060  PUSH_EXC_INFO
    # 000062  WITH_EXCEPT_START
    # 000064  POP_JUMP_IF_TRUE 1 (to 68)
    # 000066  RERAISE 2
    # 000068  POP_TOP
    # 000070  POP_EXCEPT
    # 000072  POP_TOP
    # 000074  POP_TOP
    # 000076  JUMP_FORWARD 3 (to 84)
    # 000078  COPY 3
    # 000080  POP_EXCEPT
    # 000082  RERAISE 1
    # 000084  LOAD_FAST 1 (log)
    # 000086  LOAD_ATTR 3 (NULL|self + append)
    # 000106  LOAD_FAST 0 (stream)
    # 000108  CALL 1
    # 000116  POP_TOP
    # 000118  RETURN_CONST 0 (None)
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 83 12 1e 03 9e 05 27 07
def refuse(stream, log):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.12, first line 22; 90 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (stream)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  LOAD_GLOBAL 1 (NULL + ValueError)
    # 000018  LOAD_FAST 0 (stream)
    # 000020  CALL 1
    # 000028  RAISE_VARARGS 1
    # 000030  PUSH_EXC_INFO
    # 000032  WITH_EXCEPT_START
    # 000034  POP_JUMP_IF_TRUE 1 (to 38)
    # 000036  RERAISE 2
    # 000038  POP_TOP
    # 000040  POP_EXCEPT
    # 000042  POP_TOP
    # 000044  POP_TOP
    # 000046  JUMP_FORWARD 3 (to 54)
    # 000048  COPY 3
    # 000050  POP_EXCEPT
    # 000052  RERAISE 1
    # 000054  LOAD_FAST 1 (log)
    # 000056  LOAD_ATTR 3 (NULL|self + append)
    # 000076  LOAD_FAST 0 (stream)
    # 000078  CALL 1
    # 000086  POP_TOP
    # 000088  RETURN_CONST 0 (None)
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 83 0c 0f 03 8f 05 18 07
def refuse_named(stream, log):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.12, first line 28; 124 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (stream)
    # 000004  BEFORE_WITH
    # 000006  STORE_FAST 2 (handle)
    # 000008  LOAD_FAST 2 (handle)
    # 000010  LOAD_ATTR 1 (NULL|self + check)
    # 000030  CALL 0
    # 000038  POP_TOP
    # 000040  LOAD_GLOBAL 3 (NULL + ValueError)
    # 000050  LOAD_FAST 2 (handle)
    # 000052  CALL 1
    # 000060  RAISE_VARARGS 1
    # 000062  PUSH_EXC_INFO
    # 000064  WITH_EXCEPT_START
    # 000066  POP_JUMP_IF_TRUE 1 (to 70)
    # 000068  RERAISE 2
    # 000070  POP_TOP
    # 000072  POP_EXCEPT
    # 000074  POP_TOP
    # 000076  POP_TOP
    # 000078  JUMP_FORWARD 3 (to 86)
    # 000080  COPY 3
    # 000082  POP_EXCEPT
    # 000084  RERAISE 1
    # 000086  LOAD_FAST 1 (log)
    # 000088  LOAD_ATTR 5 (NULL|self + append)
    # 000108  LOAD_FAST 0 (stream)
    # 000110  CALL 1
    # 000118  POP_TOP
    # 000120  LOAD_FAST 1 (log)
    # 000122  RETURN_VALUE
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 83 1c 1f 03 9f 05 28 07
def guarded(stream, log):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 36; 168 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (stream)
    # 000006  BEFORE_WITH
    # 000008  POP_TOP
    # 000010  LOAD_FAST 1 (log)
    # 000012  LOAD_ATTR 1 (NULL|self + append)
    # 000032  LOAD_FAST 0 (stream)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  LOAD_CONST 0 (None)
    # 000046  LOAD_CONST 0 (None)
    # 000048  LOAD_CONST 0 (None)
    # 000050  CALL 2
    # 000058  POP_TOP
    # 000060  LOAD_FAST 1 (log)
    # 000062  LOAD_ATTR 1 (NULL|self + append)
    # 000082  LOAD_FAST 1 (log)
    # 000084  CALL 1
    # 000092  POP_TOP
    # 000094  RETURN_CONST 0 (None)
    # 000096  PUSH_EXC_INFO
    # 000098  WITH_EXCEPT_START
    # 000100  POP_JUMP_IF_TRUE 1 (to 104)
    # 000102  RERAISE 2
    # 000104  POP_TOP
    # 000106  POP_EXCEPT
    # 000108  POP_TOP
    # 000110  POP_TOP
    # 000112  JUMP_BACKWARD 27 (to 60)
    # 000114  COPY 3
    # 000116  POP_EXCEPT
    # 000118  RERAISE 1
    # 000120  PUSH_EXC_INFO
    # 000122  POP_TOP
    # 000124  LOAD_FAST 1 (log)
    # 000126  LOAD_ATTR 1 (NULL|self + append)
    # 000146  LOAD_CONST 0 (None)
    # 000148  CALL 1
    # 000156  POP_TOP
    # 000158  POP_EXCEPT
    # 000160  JUMP_BACKWARD 51 (to 60)
    # 000162  COPY 3
    # 000164  POP_EXCEPT
    # 000166  RERAISE 1
    # exception table: 25 encoded bytes (validated)
    # exception bytes +0: 82 02 3c 00 84 12 30 03 96 08 3c 00 b0 05 39 07
    # exception bytes +16: b5 07 3c 00 bc 13 41 11 03
def guarded_named(stream, log):
    try:
        with stream as handle:
            handle.read()
            log.append(handle)
    except:
        log.append(None)
        return log
