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
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 16; 228 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 1 (sock)
    # 000006  LOAD_METHOD 0 (send)
    # 000028  LOAD_FAST 0 (conn)
    # 000030  LOAD_ATTR 1 (buffer)
    # 000040  PRECALL 1
    # 000044  CALL 1
    # 000054  STORE_FAST 2 (n)
    # 000056  LOAD_FAST 0 (conn)
    # 000058  LOAD_ATTR 1 (buffer)
    # 000068  POP_JUMP_FORWARD_IF_TRUE 58 (to 186)
    # 000070  LOAD_FAST 0 (conn)
    # 000072  LOAD_ATTR 2 (closing)
    # 000082  POP_JUMP_FORWARD_IF_FALSE 22 (to 128)
    # 000084  LOAD_FAST 0 (conn)
    # 000086  LOAD_METHOD 3 (lost)
    # 000108  PRECALL 0
    # 000112  CALL 0
    # 000122  POP_TOP
    # 000124  LOAD_CONST 0 (None)
    # 000126  RETURN_VALUE
    # 000128  LOAD_FAST 0 (conn)
    # 000130  LOAD_ATTR 4 (eof)
    # 000140  POP_JUMP_FORWARD_IF_FALSE 24 (to 190)
    # 000142  LOAD_FAST 1 (sock)
    # 000144  LOAD_METHOD 5 (shutdown)
    # 000166  PRECALL 0
    # 000170  CALL 0
    # 000180  POP_TOP
    # 000182  LOAD_CONST 0 (None)
    # 000184  RETURN_VALUE
    # 000186  LOAD_CONST 0 (None)
    # 000188  RETURN_VALUE
    # 000190  LOAD_CONST 0 (None)
    # 000192  RETURN_VALUE
    # 000194  PUSH_EXC_INFO
    # 000196  LOAD_GLOBAL 12 (BlockingIOError)
    # 000208  CHECK_EXC_MATCH
    # 000210  POP_JUMP_FORWARD_IF_FALSE 4 (to 220)
    # 000212  POP_TOP
    # 000214  POP_EXCEPT
    # 000216  LOAD_CONST 0 (None)
    # 000218  RETURN_VALUE
    # 000220  RERAISE 0
    # 000222  COPY 3
    # 000224  POP_EXCEPT
    # 000226  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 82 1a 41 21 00 c1 21 0a 41 2f 03 c1 2e 01 41 2f
    # exception bytes +16: 03
def return_in_with(lock, items):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.11, first line 29; 108 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (lock)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  LOAD_FAST 1 (items)
    # 000010  GET_ITER
    # 000012  FOR_ITER 20 (to 54)
    # 000014  STORE_FAST 2 (item)
    # 000016  LOAD_FAST 2 (item)
    # 000018  POP_JUMP_FORWARD_IF_FALSE 16 (to 52)
    # 000020  LOAD_FAST 2 (item)
    # 000022  SWAP 2
    # 000024  POP_TOP
    # 000026  SWAP 2
    # 000028  LOAD_CONST 0 (None)
    # 000030  LOAD_CONST 0 (None)
    # 000032  LOAD_CONST 0 (None)
    # 000034  PRECALL 2
    # 000038  CALL 2
    # 000048  POP_TOP
    # 000050  RETURN_VALUE
    # 000052  JUMP_BACKWARD 21 (to 12)
    # 000054  NOP
    # 000056  LOAD_CONST 0 (None)
    # 000058  LOAD_CONST 0 (None)
    # 000060  LOAD_CONST 0 (None)
    # 000062  PRECALL 2
    # 000066  CALL 2
    # 000076  POP_TOP
    # 000078  LOAD_CONST 0 (None)
    # 000080  RETURN_VALUE
    # 000082  PUSH_EXC_INFO
    # 000084  WITH_EXCEPT_START
    # 000086  POP_JUMP_FORWARD_IF_TRUE 4 (to 96)
    # 000088  RERAISE 2
    # 000090  COPY 3
    # 000092  POP_EXCEPT
    # 000094  RERAISE 1
    # 000096  POP_TOP
    # 000098  POP_EXCEPT
    # 000100  POP_TOP
    # 000102  POP_TOP
    # 000104  LOAD_CONST 0 (None)
    # 000106  RETURN_VALUE
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 83 0a 29 03 9a 01 29 03 a9 04 2d 07 b0 01 2d 07
def try_finally_after_tests(stream):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # redirected terminal exit copies need the implicit-return spelling
    ...
    # CPython 3.11, first line 36; 194 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (stream)
    # 000004  LOAD_ATTR 0 (raw)
    # 000014  POP_JUMP_FORWARD_IF_NONE 85 (to 186)
    # 000016  LOAD_FAST 0 (stream)
    # 000018  LOAD_ATTR 1 (closed)
    # 000028  POP_JUMP_FORWARD_IF_TRUE 80 (to 190)
    # 000030  NOP
    # 000032  LOAD_FAST 0 (stream)
    # 000034  LOAD_METHOD 2 (flush)
    # 000056  PRECALL 0
    # 000060  CALL 0
    # 000070  POP_TOP
    # 000072  LOAD_FAST 0 (stream)
    # 000074  LOAD_ATTR 0 (raw)
    # 000084  LOAD_METHOD 3 (close)
    # 000106  PRECALL 0
    # 000110  CALL 0
    # 000120  POP_TOP
    # 000122  LOAD_CONST 0 (None)
    # 000124  RETURN_VALUE
    # 000126  PUSH_EXC_INFO
    # 000128  LOAD_FAST 0 (stream)
    # 000130  LOAD_ATTR 0 (raw)
    # 000140  LOAD_METHOD 3 (close)
    # 000162  PRECALL 0
    # 000166  CALL 0
    # 000176  POP_TOP
    # 000178  RERAISE 0
    # 000180  COPY 3
    # 000182  POP_EXCEPT
    # 000184  RERAISE 1
    # 000186  LOAD_CONST 0 (None)
    # 000188  RETURN_VALUE
    # 000190  LOAD_CONST 0 (None)
    # 000192  RETURN_VALUE
    # exception table: 9 encoded bytes (validated)
    # exception bytes +0: 90 14 3f 00 bf 1b 41 1a 03
def return_from_inner_loop(rows):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.11, first line 44; 78 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (rows)
    # 000006  GET_ITER
    # 000008  FOR_ITER 15 (to 40)
    # 000010  STORE_FAST 1 (row)
    # 000012  LOAD_FAST 1 (row)
    # 000014  GET_ITER
    # 000016  FOR_ITER 10 (to 38)
    # 000018  STORE_FAST 2 (cell)
    # 000020  LOAD_FAST 2 (cell)
    # 000022  POP_JUMP_FORWARD_IF_FALSE 6 (to 36)
    # 000024  LOAD_FAST 2 (cell)
    # 000026  SWAP 2
    # 000028  POP_TOP
    # 000030  SWAP 2
    # 000032  POP_TOP
    # 000034  RETURN_VALUE
    # 000036  JUMP_BACKWARD 11 (to 16)
    # 000038  JUMP_BACKWARD 16 (to 8)
    # 000040  LOAD_CONST 0 (None)
    # 000042  RETURN_VALUE
    # 000044  PUSH_EXC_INFO
    # 000046  LOAD_GLOBAL 0 (IndexError)
    # 000058  CHECK_EXC_MATCH
    # 000060  POP_JUMP_FORWARD_IF_FALSE 4 (to 70)
    # 000062  POP_TOP
    # 000064  POP_EXCEPT
    # 000066  LOAD_CONST 0 (None)
    # 000068  RETURN_VALUE
    # 000070  RERAISE 0
    # 000072  COPY 3
    # 000074  POP_EXCEPT
    # 000076  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 0f 16 00 92 02 16 00 96 0a 24 03 a3 01 24 03
def read_zones(source, zones):
    try:
        with source.open('r') as f:
            for zone in f:
                zone = zone.strip()
                if zone:
                    zones.add(zone)
    except (ImportError, FileNotFoundError):
        pass
    return zones
