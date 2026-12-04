# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Finally suites around nested try statements, and a branching finally.'
def close_if_open(worker, stream):
    try:
        worker.run(stream)
    finally:
        if stream:
            stream.close()
    worker.done()
def guarded_step(worker, stream):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.10, first line 15; 80 code bytes
    # 000000  SETUP_FINALLY 34 (to 70)
    # 000002  LOAD_FAST 1 (stream)
    # 000004  POP_JUMP_IF_FALSE 24 (to 48)
    # 000006  SETUP_FINALLY 7 (to 22)
    # 000008  LOAD_FAST 0 (worker)
    # 000010  LOAD_METHOD 0 (run)
    # 000012  LOAD_FAST 1 (stream)
    # 000014  CALL_METHOD 1
    # 000016  POP_TOP
    # 000018  POP_BLOCK
    # 000020  JUMP_FORWARD 13 (to 48)
    # 000022  DUP_TOP
    # 000024  LOAD_GLOBAL 1 (KeyError)
    # 000026  JUMP_IF_NOT_EXC_MATCH 23 (to 46)
    # 000028  POP_TOP
    # 000030  POP_TOP
    # 000032  POP_TOP
    # 000034  LOAD_FAST 0 (worker)
    # 000036  LOAD_METHOD 2 (recover)
    # 000038  CALL_METHOD 0
    # 000040  POP_TOP
    # 000042  POP_EXCEPT
    # 000044  JUMP_FORWARD 1 (to 48)
    # 000046  RERAISE 0
    # 000048  LOAD_FAST 0 (worker)
    # 000050  LOAD_METHOD 3 (finish)
    # 000052  CALL_METHOD 0
    # 000054  POP_TOP
    # 000056  POP_BLOCK
    # 000058  LOAD_FAST 1 (stream)
    # 000060  LOAD_METHOD 4 (close)
    # 000062  CALL_METHOD 0
    # 000064  POP_TOP
    # 000066  LOAD_CONST 0 (None)
    # 000068  RETURN_VALUE
    # 000070  LOAD_FAST 1 (stream)
    # 000072  LOAD_METHOD 4 (close)
    # 000074  CALL_METHOD 0
    # 000076  POP_TOP
    # 000078  RERAISE 0
def report_and_raise(worker, stream):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.10, first line 27; 78 code bytes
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
def looped_step(worker, streams):
    for stream in streams:
        try:
            try:
                worker.run(stream)
            except KeyError:
                worker.recover()
            worker.finish()
        finally:
            stream.close()
    return worker
