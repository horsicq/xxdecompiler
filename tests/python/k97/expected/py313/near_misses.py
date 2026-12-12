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
        return None
    else:
        if not conn.buffer:
            if conn.closing:
                conn.lost()
                return None
            if conn.eof:
                sock.shutdown()
                return None
            return None
        return None
def return_in_with(lock, items):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.13, first line 29; 118 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (lock)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  LOAD_FAST 1 (items)
    # 000010  GET_ITER
    # 000012  FOR_ITER 23 (to 62)
    # 000016  STORE_FAST 2 (item)
    # 000018  LOAD_FAST 2 (item)
    # 000020  TO_BOOL
    # 000028  POP_JUMP_IF_TRUE 2 (to 36)
    # 000032  JUMP_BACKWARD 12 (to 12)
    # 000036  LOAD_FAST 2 (item)
    # 000038  SWAP 2
    # 000040  POP_TOP
    # 000042  SWAP 2
    # 000044  LOAD_CONST 0 (None)
    # 000046  LOAD_CONST 0 (None)
    # 000048  LOAD_CONST 0 (None)
    # 000050  CALL 2
    # 000058  POP_TOP
    # 000060  RETURN_VALUE
    # 000062  END_FOR
    # 000064  POP_TOP
    # 000066  LOAD_CONST 0 (None)
    # 000068  LOAD_CONST 0 (None)
    # 000070  LOAD_CONST 0 (None)
    # 000072  CALL 2
    # 000080  POP_TOP
    # 000082  RETURN_CONST 0 (None)
    # 000084  PUSH_EXC_INFO
    # 000086  WITH_EXCEPT_START
    # 000088  TO_BOOL
    # 000096  POP_JUMP_IF_TRUE 1 (to 102)
    # 000100  RERAISE 2
    # 000102  POP_TOP
    # 000104  POP_EXCEPT
    # 000106  POP_TOP
    # 000108  POP_TOP
    # 000110  RETURN_CONST 0 (None)
    # 000112  COPY 3
    # 000114  POP_EXCEPT
    # 000116  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 83 0b 2a 03 92 03 2a 03 9f 02 2a 03 aa 0a 38 07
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
    # CPython 3.13, first line 44; 100 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (rows)
    # 000006  GET_ITER
    # 000008  FOR_ITER 25 (to 62)
    # 000012  STORE_FAST 1 (row)
    # 000014  LOAD_FAST 1 (row)
    # 000016  GET_ITER
    # 000018  FOR_ITER 16 (to 54)
    # 000022  STORE_FAST 2 (cell)
    # 000024  LOAD_FAST 2 (cell)
    # 000026  TO_BOOL
    # 000034  POP_JUMP_IF_TRUE 2 (to 42)
    # 000038  JUMP_BACKWARD 12 (to 18)
    # 000042  LOAD_FAST 2 (cell)
    # 000044  SWAP 2
    # 000046  POP_TOP
    # 000048  SWAP 2
    # 000050  POP_TOP
    # 000052  RETURN_VALUE
    # 000054  END_FOR
    # 000056  POP_TOP
    # 000058  JUMP_BACKWARD 27 (to 8)
    # 000062  END_FOR
    # 000064  POP_TOP
    # 000066  RETURN_CONST 0 (None)
    # 000068  PUSH_EXC_INFO
    # 000070  LOAD_GLOBAL 0 (IndexError)
    # 000080  CHECK_EXC_MATCH
    # 000082  POP_JUMP_IF_FALSE 3 (to 92)
    # 000086  POP_TOP
    # 000088  POP_EXCEPT
    # 000090  RETURN_CONST 0 (None)
    # 000092  RERAISE 0
    # 000094  COPY 3
    # 000096  POP_EXCEPT
    # 000098  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 0f 22 00 95 05 22 00 9b 06 22 00 a2 0a 2f 03
    # exception bytes +16: ae 01 2f 03
def read_zones(source, zones):
    try:
        with source.open('r') as f:
            for zone in f:
                zone = zone.strip()
                if zone:
                    zones.add(zone)
    except (ImportError, FileNotFoundError):
        pass
    else:
        return zones
    return zones
