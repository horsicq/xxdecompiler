# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K97 fixture: near misses of the K97 rules that must stay refused (one fact each).'
def break_in_handler(name, path):
    head, tail = path.split(name)
    while head and tail:
        try:
            path.remove(head)
        except OSError:
            return None
        head, tail = path.split(head)
def tests_after_try(conn, sock):
    try:
        n = sock.send(conn.buffer)
    except BlockingIOError:
        pass
    else:
        if not conn.buffer:
            if conn.closing:
                conn.lost()
                return None
            if conn.eof:
                sock.shutdown()
                return None
            return None
def return_in_with(lock, items):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.12, first line 29; 96 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (lock)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  LOAD_FAST 1 (items)
    # 000010  GET_ITER
    # 000012  FOR_ITER 17 (to 50)
    # 000016  STORE_FAST 2 (item)
    # 000018  LOAD_FAST 2 (item)
    # 000020  POP_JUMP_IF_TRUE 1 (to 24)
    # 000022  JUMP_BACKWARD 6 (to 12)
    # 000024  LOAD_FAST 2 (item)
    # 000026  SWAP 2
    # 000028  POP_TOP
    # 000030  SWAP 2
    # 000032  LOAD_CONST 0 (None)
    # 000034  LOAD_CONST 0 (None)
    # 000036  LOAD_CONST 0 (None)
    # 000038  CALL 2
    # 000046  POP_TOP
    # 000048  RETURN_VALUE
    # 000050  END_FOR
    # 000052  NOP
    # 000054  LOAD_CONST 0 (None)
    # 000056  LOAD_CONST 0 (None)
    # 000058  LOAD_CONST 0 (None)
    # 000060  CALL 2
    # 000068  POP_TOP
    # 000070  RETURN_CONST 0 (None)
    # 000072  PUSH_EXC_INFO
    # 000074  WITH_EXCEPT_START
    # 000076  POP_JUMP_IF_TRUE 1 (to 80)
    # 000078  RERAISE 2
    # 000080  POP_TOP
    # 000082  POP_EXCEPT
    # 000084  POP_TOP
    # 000086  POP_TOP
    # 000088  RETURN_CONST 0 (None)
    # 000090  COPY 3
    # 000092  POP_EXCEPT
    # 000094  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 83 08 24 03 8c 03 24 03 99 01 24 03 a4 05 2d 07
def try_finally_after_tests(stream):
    if stream.raw is not None:
        if not stream.closed:
            try:
                stream.flush()
            finally:
                stream.raw.close()
            return None
        return None
def return_from_inner_loop(rows):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.12, first line 44; 80 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (rows)
    # 000006  GET_ITER
    # 000008  FOR_ITER 17 (to 46)
    # 000012  STORE_FAST 1 (row)
    # 000014  LOAD_FAST 1 (row)
    # 000016  GET_ITER
    # 000018  FOR_ITER 10 (to 42)
    # 000022  STORE_FAST 2 (cell)
    # 000024  LOAD_FAST 2 (cell)
    # 000026  POP_JUMP_IF_TRUE 1 (to 30)
    # 000028  JUMP_BACKWARD 6 (to 18)
    # 000030  LOAD_FAST 2 (cell)
    # 000032  SWAP 2
    # 000034  POP_TOP
    # 000036  SWAP 2
    # 000038  POP_TOP
    # 000040  RETURN_VALUE
    # 000042  END_FOR
    # 000044  JUMP_BACKWARD 19 (to 8)
    # 000046  END_FOR
    # 000048  RETURN_CONST 0 (None)
    # 000050  PUSH_EXC_INFO
    # 000052  LOAD_GLOBAL 0 (IndexError)
    # 000062  CHECK_EXC_MATCH
    # 000064  POP_JUMP_IF_FALSE 3 (to 72)
    # 000066  POP_TOP
    # 000068  POP_EXCEPT
    # 000070  RETURN_CONST 0 (None)
    # 000072  RERAISE 0
    # 000074  COPY 3
    # 000076  POP_EXCEPT
    # 000078  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 0c 19 00 8f 05 19 00 95 03 19 00 99 09 25 03
    # exception bytes +16: a4 01 25 03
def read_zones(source, zones):
    try:
        with source.open('r') as f:
            for zone in f:
                zone = zone.strip()
                if zone:
                    zones.add(zone)
            pass
    except (ImportError, FileNotFoundError):
        pass
    else:
        return zones
    return zones
