# INCOMPLETE Python module; marked fallback bodies are not recovered source
def fused(worker, stream):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.14, first line 7; 192 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (worker)
    # 000006  LOAD_ATTR 1 (run + NULL|self)
    # 000026  LOAD_FAST_BORROW 1 (stream)
    # 000028  CALL 1
    # 000036  POP_TOP
    # 000038  NOP
    # 000040  LOAD_FAST 1 (stream)
    # 000042  LOAD_ATTR 7 (close + NULL|self)
    # 000062  CALL 0
    # 000070  POP_TOP
    # 000072  LOAD_FAST 1 (stream)
    # 000074  RETURN_VALUE
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 2 (KeyError)
    # 000088  CHECK_EXC_MATCH
    # 000090  POP_JUMP_IF_FALSE 24 (to 142)
    # 000094  NOT_TAKEN
    # 000096  STORE_FAST 2 (error)
    # 000098  LOAD_FAST 0 (worker)
    # 000100  LOAD_ATTR 5 (report + NULL|self)
    # 000120  LOAD_FAST 2 (error)
    # 000122  CALL 1
    # 000130  POP_TOP
    # 000132  RAISE_VARARGS 0
    # 000134  LOAD_CONST 0 (None)
    # 000136  STORE_FAST 2 (error)
    # 000138  DELETE_FAST 2 (error)
    # 000140  RERAISE 1
    # 000142  RERAISE 0
    # 000144  COPY 3
    # 000146  POP_EXCEPT
    # 000148  RERAISE 1
    # 000150  PUSH_EXC_INFO
    # 000152  LOAD_FAST 1 (stream)
    # 000154  LOAD_ATTR 7 (close + NULL|self)
    # 000174  CALL 0
    # 000182  POP_TOP
    # 000184  RERAISE 0
    # 000186  COPY 3
    # 000188  POP_EXCEPT
    # 000190  RERAISE 1
    # exception table: 32 encoded bytes (validated)
    # exception bytes +0: 82 11 26 00 a6 0b 41 08 03 b1 12 41 03 03 c1 03
    # exception bytes +16: 05 41 08 03 c1 08 03 41 0b 00 c1 0b 12 41 1d 03
def fused_else(worker, stream):
    try:
        worker.run(stream)
    except KeyError as error:
        worker.report(error)
    else:
        worker.done()
    finally:
        stream.close()
    return stream
def one_line_try_pass(worker, stream):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.14, first line 30; 192 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (worker)
    # 000006  LOAD_ATTR 1 (run + NULL|self)
    # 000026  LOAD_FAST_BORROW 1 (stream)
    # 000028  CALL 1
    # 000036  POP_TOP
    # 000038  NOP
    # 000040  LOAD_FAST 1 (stream)
    # 000042  LOAD_ATTR 7 (close + NULL|self)
    # 000062  CALL 0
    # 000070  POP_TOP
    # 000072  LOAD_FAST 1 (stream)
    # 000074  RETURN_VALUE
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 2 (KeyError)
    # 000088  CHECK_EXC_MATCH
    # 000090  POP_JUMP_IF_FALSE 24 (to 142)
    # 000094  NOT_TAKEN
    # 000096  STORE_FAST 2 (error)
    # 000098  LOAD_FAST 0 (worker)
    # 000100  LOAD_ATTR 5 (report + NULL|self)
    # 000120  LOAD_FAST 2 (error)
    # 000122  CALL 1
    # 000130  POP_TOP
    # 000132  RAISE_VARARGS 0
    # 000134  LOAD_CONST 0 (None)
    # 000136  STORE_FAST 2 (error)
    # 000138  DELETE_FAST 2 (error)
    # 000140  RERAISE 1
    # 000142  RERAISE 0
    # 000144  COPY 3
    # 000146  POP_EXCEPT
    # 000148  RERAISE 1
    # 000150  PUSH_EXC_INFO
    # 000152  LOAD_FAST 1 (stream)
    # 000154  LOAD_ATTR 7 (close + NULL|self)
    # 000174  CALL 0
    # 000182  POP_TOP
    # 000184  RERAISE 0
    # 000186  COPY 3
    # 000188  POP_EXCEPT
    # 000190  RERAISE 1
    # exception table: 32 encoded bytes (validated)
    # exception bytes +0: 82 11 26 00 a6 0b 41 08 03 b1 12 41 03 03 c1 03
    # exception bytes +16: 05 41 08 03 c1 08 03 41 0b 00 c1 0b 12 41 1d 03
def nested_try_pass(worker, stream):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.14, first line 42; 194 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST_BORROW 0 (worker)
    # 000008  LOAD_ATTR 1 (run + NULL|self)
    # 000028  LOAD_FAST_BORROW 1 (stream)
    # 000030  CALL 1
    # 000038  POP_TOP
    # 000040  NOP
    # 000042  LOAD_FAST 1 (stream)
    # 000044  LOAD_ATTR 7 (close + NULL|self)
    # 000064  CALL 0
    # 000072  POP_TOP
    # 000074  LOAD_FAST 1 (stream)
    # 000076  RETURN_VALUE
    # 000078  PUSH_EXC_INFO
    # 000080  LOAD_GLOBAL 2 (KeyError)
    # 000090  CHECK_EXC_MATCH
    # 000092  POP_JUMP_IF_FALSE 24 (to 144)
    # 000096  NOT_TAKEN
    # 000098  STORE_FAST 2 (error)
    # 000100  LOAD_FAST 0 (worker)
    # 000102  LOAD_ATTR 5 (report + NULL|self)
    # 000122  LOAD_FAST 2 (error)
    # 000124  CALL 1
    # 000132  POP_TOP
    # 000134  RAISE_VARARGS 0
    # 000136  LOAD_CONST 0 (None)
    # 000138  STORE_FAST 2 (error)
    # 000140  DELETE_FAST 2 (error)
    # 000142  RERAISE 1
    # 000144  RERAISE 0
    # 000146  COPY 3
    # 000148  POP_EXCEPT
    # 000150  RERAISE 1
    # 000152  PUSH_EXC_INFO
    # 000154  LOAD_FAST 1 (stream)
    # 000156  LOAD_ATTR 7 (close + NULL|self)
    # 000176  CALL 0
    # 000184  POP_TOP
    # 000186  RERAISE 0
    # 000188  COPY 3
    # 000190  POP_EXCEPT
    # 000192  RERAISE 1
    # exception table: 32 encoded bytes (validated)
    # exception bytes +0: 83 11 27 00 a7 0b 41 09 03 b2 12 41 04 03 c1 04
    # exception bytes +16: 05 41 09 03 c1 09 03 41 0c 00 c1 0c 12 41 1e 03
def nested_else_pass(worker, stream):
    try:
        try:
            worker.run(stream)
        except KeyError as error:
            worker.report(error)
        else:
            worker.done()
        pass
    finally:
        stream.close()
    return stream
def return_arm(value):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # finally suite crosses an unprotected effectful continuation
    ...
    # CPython 3.14, first line 69; 108 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (value)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 15 (to 48)
    # 000018  NOT_TAKEN
    # 000020  NOP
    # 000022  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000032  LOAD_FAST_BORROW 0 (value)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  LOAD_SMALL_INT 1
    # 000046  RETURN_VALUE
    # 000048  NOP
    # 000050  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000060  LOAD_FAST_BORROW 0 (value)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  LOAD_SMALL_INT 2
    # 000074  RETURN_VALUE
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000088  LOAD_FAST 0 (value)
    # 000090  CALL 1
    # 000098  POP_TOP
    # 000100  RERAISE 0
    # 000102  COPY 3
    # 000104  POP_EXCEPT
    # 000106  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 82 07 26 00 a6 0d 33 03
def return_arm_pass(value):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # finally suite crosses an unprotected effectful continuation
    ...
    # CPython 3.14, first line 78; 108 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (value)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 15 (to 48)
    # 000018  NOT_TAKEN
    # 000020  NOP
    # 000022  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000032  LOAD_FAST_BORROW 0 (value)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  LOAD_SMALL_INT 1
    # 000046  RETURN_VALUE
    # 000048  NOP
    # 000050  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000060  LOAD_FAST_BORROW 0 (value)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  LOAD_SMALL_INT 2
    # 000074  RETURN_VALUE
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000088  LOAD_FAST 0 (value)
    # 000090  CALL 1
    # 000098  POP_TOP
    # 000100  RERAISE 0
    # 000102  COPY 3
    # 000104  POP_EXCEPT
    # 000106  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 82 07 26 00 a6 0d 33 03
def raise_arm_pass(value):
    try:
        if value:
            raise ValueError(value)
        pass
    finally:
        cleanup(value)
def two_jumps_pass(a, b):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # finally suite crosses an unprotected effectful continuation
    ...
    # CPython 3.14, first line 97; 124 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (a)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 23 (to 64)
    # 000018  NOT_TAKEN
    # 000020  LOAD_FAST_BORROW 1 (b)
    # 000022  TO_BOOL
    # 000030  POP_JUMP_IF_FALSE 15 (to 64)
    # 000034  NOT_TAKEN
    # 000036  NOP
    # 000038  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000048  LOAD_FAST_BORROW 0 (a)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  LOAD_SMALL_INT 1
    # 000062  RETURN_VALUE
    # 000064  NOP
    # 000066  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000076  LOAD_FAST_BORROW 0 (a)
    # 000078  CALL 1
    # 000086  POP_TOP
    # 000088  LOAD_CONST 1 (None)
    # 000090  RETURN_VALUE
    # 000092  PUSH_EXC_INFO
    # 000094  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000104  LOAD_FAST 0 (a)
    # 000106  CALL 1
    # 000114  POP_TOP
    # 000116  RERAISE 0
    # 000118  COPY 3
    # 000120  POP_EXCEPT
    # 000122  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 07 2e 00 8a 07 2e 00 ae 0d 3b 03
def two_jumps(a, b):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # finally suite crosses an unprotected effectful continuation
    ...
    # CPython 3.14, first line 106; 122 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (a)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 23 (to 64)
    # 000018  NOT_TAKEN
    # 000020  LOAD_FAST_BORROW 1 (b)
    # 000022  TO_BOOL
    # 000030  POP_JUMP_IF_FALSE 15 (to 64)
    # 000034  NOT_TAKEN
    # 000036  NOP
    # 000038  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000048  LOAD_FAST_BORROW 0 (a)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  LOAD_SMALL_INT 1
    # 000062  RETURN_VALUE
    # 000064  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000074  LOAD_FAST_BORROW 0 (a)
    # 000076  CALL 1
    # 000084  POP_TOP
    # 000086  LOAD_CONST 1 (None)
    # 000088  RETURN_VALUE
    # 000090  PUSH_EXC_INFO
    # 000092  LOAD_GLOBAL 1 (cleanup + NULL)
    # 000102  LOAD_FAST 0 (a)
    # 000104  CALL 1
    # 000112  POP_TOP
    # 000114  RERAISE 0
    # 000116  COPY 3
    # 000118  POP_EXCEPT
    # 000120  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 07 2d 00 8a 07 2d 00 ad 0d 3a 03
