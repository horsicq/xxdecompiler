# INCOMPLETE Python module; marked fallback bodies are not recovered source
def fused(worker, stream):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.10, first line 7; 78 code bytes
    # 000000  SETUP_FINALLY 33 (to 68)
    # 000002  SETUP_FINALLY 7 (to 18)
    # 000004  LOAD_FAST 0 (worker)
    # 000006  LOAD_METHOD 0 (run)
    # 000008  LOAD_FAST 1 (stream)
    # 000010  CALL_METHOD 1
    # 000012  POP_TOP
    # 000014  POP_BLOCK
    # 000016  JUMP_FORWARD 18 (to 54)
    # 000018  DUP_TOP
    # 000020  LOAD_GLOBAL 1 (KeyError)
    # 000022  JUMP_IF_NOT_EXC_MATCH 26 (to 52)
    # 000024  POP_TOP
    # 000026  STORE_FAST 2 (error)
    # 000028  POP_TOP
    # 000030  SETUP_FINALLY 6 (to 44)
    # 000032  LOAD_FAST 0 (worker)
    # 000034  LOAD_METHOD 2 (report)
    # 000036  LOAD_FAST 2 (error)
    # 000038  CALL_METHOD 1
    # 000040  POP_TOP
    # 000042  RAISE_VARARGS 0
    # 000044  LOAD_CONST 0 (None)
    # 000046  STORE_FAST 2 (error)
    # 000048  DELETE_FAST 2 (error)
    # 000050  RERAISE 1
    # 000052  RERAISE 0
    # 000054  POP_BLOCK
    # 000056  LOAD_FAST 1 (stream)
    # 000058  LOAD_METHOD 3 (close)
    # 000060  CALL_METHOD 0
    # 000062  POP_TOP
    # 000064  LOAD_FAST 1 (stream)
    # 000066  RETURN_VALUE
    # 000068  LOAD_FAST 1 (stream)
    # 000070  LOAD_METHOD 3 (close)
    # 000072  CALL_METHOD 0
    # 000074  POP_TOP
    # 000076  RERAISE 0
def fused_else(worker, stream):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.10, first line 18; 110 code bytes
    # 000000  SETUP_FINALLY 49 (to 100)
    # 000002  SETUP_FINALLY 7 (to 18)
    # 000004  LOAD_FAST 0 (worker)
    # 000006  LOAD_METHOD 0 (run)
    # 000008  LOAD_FAST 1 (stream)
    # 000010  CALL_METHOD 1
    # 000012  POP_TOP
    # 000014  POP_BLOCK
    # 000016  JUMP_FORWARD 23 (to 64)
    # 000018  DUP_TOP
    # 000020  LOAD_GLOBAL 1 (KeyError)
    # 000022  JUMP_IF_NOT_EXC_MATCH 31 (to 62)
    # 000024  POP_TOP
    # 000026  STORE_FAST 2 (error)
    # 000028  POP_TOP
    # 000030  SETUP_FINALLY 11 (to 54)
    # 000032  LOAD_FAST 0 (worker)
    # 000034  LOAD_METHOD 2 (report)
    # 000036  LOAD_FAST 2 (error)
    # 000038  CALL_METHOD 1
    # 000040  POP_TOP
    # 000042  POP_BLOCK
    # 000044  POP_EXCEPT
    # 000046  LOAD_CONST 0 (None)
    # 000048  STORE_FAST 2 (error)
    # 000050  DELETE_FAST 2 (error)
    # 000052  JUMP_FORWARD 16 (to 86)
    # 000054  LOAD_CONST 0 (None)
    # 000056  STORE_FAST 2 (error)
    # 000058  DELETE_FAST 2 (error)
    # 000060  RERAISE 1
    # 000062  RERAISE 0
    # 000064  LOAD_FAST 0 (worker)
    # 000066  LOAD_METHOD 3 (done)
    # 000068  CALL_METHOD 0
    # 000070  POP_TOP
    # 000072  POP_BLOCK
    # 000074  LOAD_FAST 1 (stream)
    # 000076  LOAD_METHOD 4 (close)
    # 000078  CALL_METHOD 0
    # 000080  POP_TOP
    # 000082  LOAD_FAST 1 (stream)
    # 000084  RETURN_VALUE
    # 000086  POP_BLOCK
    # 000088  LOAD_FAST 1 (stream)
    # 000090  LOAD_METHOD 4 (close)
    # 000092  CALL_METHOD 0
    # 000094  POP_TOP
    # 000096  LOAD_FAST 1 (stream)
    # 000098  RETURN_VALUE
    # 000100  LOAD_FAST 1 (stream)
    # 000102  LOAD_METHOD 4 (close)
    # 000104  CALL_METHOD 0
    # 000106  POP_TOP
    # 000108  RERAISE 0
def one_line_try_pass(worker, stream):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.10, first line 30; 78 code bytes
    # 000000  SETUP_FINALLY 33 (to 68)
    # 000002  SETUP_FINALLY 7 (to 18)
    # 000004  LOAD_FAST 0 (worker)
    # 000006  LOAD_METHOD 0 (run)
    # 000008  LOAD_FAST 1 (stream)
    # 000010  CALL_METHOD 1
    # 000012  POP_TOP
    # 000014  POP_BLOCK
    # 000016  JUMP_FORWARD 18 (to 54)
    # 000018  DUP_TOP
    # 000020  LOAD_GLOBAL 1 (KeyError)
    # 000022  JUMP_IF_NOT_EXC_MATCH 26 (to 52)
    # 000024  POP_TOP
    # 000026  STORE_FAST 2 (error)
    # 000028  POP_TOP
    # 000030  SETUP_FINALLY 6 (to 44)
    # 000032  LOAD_FAST 0 (worker)
    # 000034  LOAD_METHOD 2 (report)
    # 000036  LOAD_FAST 2 (error)
    # 000038  CALL_METHOD 1
    # 000040  POP_TOP
    # 000042  RAISE_VARARGS 0
    # 000044  LOAD_CONST 0 (None)
    # 000046  STORE_FAST 2 (error)
    # 000048  DELETE_FAST 2 (error)
    # 000050  RERAISE 1
    # 000052  RERAISE 0
    # 000054  POP_BLOCK
    # 000056  LOAD_FAST 1 (stream)
    # 000058  LOAD_METHOD 3 (close)
    # 000060  CALL_METHOD 0
    # 000062  POP_TOP
    # 000064  LOAD_FAST 1 (stream)
    # 000066  RETURN_VALUE
    # 000068  LOAD_FAST 1 (stream)
    # 000070  LOAD_METHOD 3 (close)
    # 000072  CALL_METHOD 0
    # 000074  POP_TOP
    # 000076  RERAISE 0
def nested_try_pass(worker, stream):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.10, first line 42; 78 code bytes
    # 000000  SETUP_FINALLY 33 (to 68)
    # 000002  SETUP_FINALLY 7 (to 18)
    # 000004  LOAD_FAST 0 (worker)
    # 000006  LOAD_METHOD 0 (run)
    # 000008  LOAD_FAST 1 (stream)
    # 000010  CALL_METHOD 1
    # 000012  POP_TOP
    # 000014  POP_BLOCK
    # 000016  JUMP_FORWARD 18 (to 54)
    # 000018  DUP_TOP
    # 000020  LOAD_GLOBAL 1 (KeyError)
    # 000022  JUMP_IF_NOT_EXC_MATCH 26 (to 52)
    # 000024  POP_TOP
    # 000026  STORE_FAST 2 (error)
    # 000028  POP_TOP
    # 000030  SETUP_FINALLY 6 (to 44)
    # 000032  LOAD_FAST 0 (worker)
    # 000034  LOAD_METHOD 2 (report)
    # 000036  LOAD_FAST 2 (error)
    # 000038  CALL_METHOD 1
    # 000040  POP_TOP
    # 000042  RAISE_VARARGS 0
    # 000044  LOAD_CONST 0 (None)
    # 000046  STORE_FAST 2 (error)
    # 000048  DELETE_FAST 2 (error)
    # 000050  RERAISE 1
    # 000052  RERAISE 0
    # 000054  POP_BLOCK
    # 000056  LOAD_FAST 1 (stream)
    # 000058  LOAD_METHOD 3 (close)
    # 000060  CALL_METHOD 0
    # 000062  POP_TOP
    # 000064  LOAD_FAST 1 (stream)
    # 000066  RETURN_VALUE
    # 000068  LOAD_FAST 1 (stream)
    # 000070  LOAD_METHOD 3 (close)
    # 000072  CALL_METHOD 0
    # 000074  POP_TOP
    # 000076  RERAISE 0
def nested_else_pass(worker, stream):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.10, first line 55; 96 code bytes
    # 000000  SETUP_FINALLY 42 (to 86)
    # 000002  SETUP_FINALLY 7 (to 18)
    # 000004  LOAD_FAST 0 (worker)
    # 000006  LOAD_METHOD 0 (run)
    # 000008  LOAD_FAST 1 (stream)
    # 000010  CALL_METHOD 1
    # 000012  POP_TOP
    # 000014  POP_BLOCK
    # 000016  JUMP_FORWARD 23 (to 64)
    # 000018  DUP_TOP
    # 000020  LOAD_GLOBAL 1 (KeyError)
    # 000022  JUMP_IF_NOT_EXC_MATCH 31 (to 62)
    # 000024  POP_TOP
    # 000026  STORE_FAST 2 (error)
    # 000028  POP_TOP
    # 000030  SETUP_FINALLY 11 (to 54)
    # 000032  LOAD_FAST 0 (worker)
    # 000034  LOAD_METHOD 2 (report)
    # 000036  LOAD_FAST 2 (error)
    # 000038  CALL_METHOD 1
    # 000040  POP_TOP
    # 000042  POP_BLOCK
    # 000044  POP_EXCEPT
    # 000046  LOAD_CONST 0 (None)
    # 000048  STORE_FAST 2 (error)
    # 000050  DELETE_FAST 2 (error)
    # 000052  JUMP_FORWARD 9 (to 72)
    # 000054  LOAD_CONST 0 (None)
    # 000056  STORE_FAST 2 (error)
    # 000058  DELETE_FAST 2 (error)
    # 000060  RERAISE 1
    # 000062  RERAISE 0
    # 000064  LOAD_FAST 0 (worker)
    # 000066  LOAD_METHOD 3 (done)
    # 000068  CALL_METHOD 0
    # 000070  POP_TOP
    # 000072  POP_BLOCK
    # 000074  LOAD_FAST 1 (stream)
    # 000076  LOAD_METHOD 4 (close)
    # 000078  CALL_METHOD 0
    # 000080  POP_TOP
    # 000082  LOAD_FAST 1 (stream)
    # 000084  RETURN_VALUE
    # 000086  LOAD_FAST 1 (stream)
    # 000088  LOAD_METHOD 4 (close)
    # 000090  CALL_METHOD 0
    # 000092  POP_TOP
    # 000094  RERAISE 0
def return_arm(value):
    try:
        if value:
            return 1
    finally:
        cleanup(value)
    return 2
def return_arm_pass(value):
    try:
        if value:
            return 1
    finally:
        cleanup(value)
    return 2
def raise_arm_pass(value):
    try:
        if value:
            raise ValueError(value)
        pass
    finally:
        cleanup(value)
def two_jumps_pass(a, b):
    try:
        if a and b:
            return 1
        pass
    finally:
        cleanup(a)
def two_jumps(a, b):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 106; 62 code bytes
    # 000000  SETUP_FINALLY 25 (to 52)
    # 000002  LOAD_FAST 0 (a)
    # 000004  POP_JUMP_IF_FALSE 12 (to 24)
    # 000006  LOAD_FAST 1 (b)
    # 000008  POP_JUMP_IF_FALSE 19 (to 38)
    # 000010  POP_BLOCK
    # 000012  LOAD_GLOBAL 0 (cleanup)
    # 000014  LOAD_FAST 0 (a)
    # 000016  CALL_FUNCTION 1
    # 000018  POP_TOP
    # 000020  LOAD_CONST 1 (1)
    # 000022  RETURN_VALUE
    # 000024  POP_BLOCK
    # 000026  LOAD_GLOBAL 0 (cleanup)
    # 000028  LOAD_FAST 0 (a)
    # 000030  CALL_FUNCTION 1
    # 000032  POP_TOP
    # 000034  LOAD_CONST 0 (None)
    # 000036  RETURN_VALUE
    # 000038  POP_BLOCK
    # 000040  LOAD_GLOBAL 0 (cleanup)
    # 000042  LOAD_FAST 0 (a)
    # 000044  CALL_FUNCTION 1
    # 000046  POP_TOP
    # 000048  LOAD_CONST 0 (None)
    # 000050  RETURN_VALUE
    # 000052  LOAD_GLOBAL 0 (cleanup)
    # 000054  LOAD_FAST 0 (a)
    # 000056  CALL_FUNCTION 1
    # 000058  POP_TOP
    # 000060  RERAISE 0
