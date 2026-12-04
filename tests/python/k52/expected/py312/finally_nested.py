# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Finally suites around nested try statements, and a branching finally.'
def close_if_open(worker, stream):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally/with cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.12, first line 6; 158 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (worker)
    # 000006  LOAD_ATTR 1 (NULL|self + run)
    # 000026  LOAD_FAST 1 (stream)
    # 000028  CALL 1
    # 000036  POP_TOP
    # 000038  LOAD_FAST 1 (stream)
    # 000040  POP_JUMP_IF_FALSE 17 (to 76)
    # 000042  LOAD_FAST 1 (stream)
    # 000044  LOAD_ATTR 3 (NULL|self + close)
    # 000064  CALL 0
    # 000072  POP_TOP
    # 000074  NOP
    # 000076  LOAD_FAST 0 (worker)
    # 000078  LOAD_ATTR 5 (NULL|self + done)
    # 000098  CALL 0
    # 000106  POP_TOP
    # 000108  RETURN_CONST 0 (None)
    # 000110  PUSH_EXC_INFO
    # 000112  LOAD_FAST 1 (stream)
    # 000114  POP_JUMP_IF_FALSE 17 (to 150)
    # 000116  LOAD_FAST 1 (stream)
    # 000118  LOAD_ATTR 3 (NULL|self + close)
    # 000138  CALL 0
    # 000146  POP_TOP
    # 000148  RERAISE 0
    # 000150  RERAISE 0
    # 000152  COPY 3
    # 000154  POP_EXCEPT
    # 000156  RERAISE 1
    # exception table: 9 encoded bytes (validated)
    # exception bytes +0: 82 11 37 00 b7 15 41 0c 03
def guarded_step(worker, stream):
    try:
        if stream:
            try:
                worker.run(stream)
            except KeyError:
                worker.recover()
        worker.finish()
    finally:
        stream.close()
def report_and_raise(worker, stream):
    try:
        worker.run(stream)
    except KeyError as error:
        worker.report(error)
        raise
    finally:
        stream.close()
    return stream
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
