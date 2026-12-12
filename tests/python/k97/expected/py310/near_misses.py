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
    # CPython 3.10, first line 16; 88 code bytes
    # 000000  SETUP_FINALLY 8 (to 18)
    # 000002  LOAD_FAST 1 (sock)
    # 000004  LOAD_METHOD 0 (send)
    # 000006  LOAD_FAST 0 (conn)
    # 000008  LOAD_ATTR 1 (buffer)
    # 000010  CALL_METHOD 1
    # 000012  STORE_FAST 2 (n)
    # 000014  POP_BLOCK
    # 000016  JUMP_FORWARD 10 (to 38)
    # 000018  DUP_TOP
    # 000020  LOAD_GLOBAL 2 (BlockingIOError)
    # 000022  JUMP_IF_NOT_EXC_MATCH 18 (to 36)
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  POP_TOP
    # 000030  POP_EXCEPT
    # 000032  LOAD_CONST 0 (None)
    # 000034  RETURN_VALUE
    # 000036  RERAISE 0
    # 000038  LOAD_FAST 0 (conn)
    # 000040  LOAD_ATTR 1 (buffer)
    # 000042  POP_JUMP_IF_TRUE 40 (to 80)
    # 000044  LOAD_FAST 0 (conn)
    # 000046  LOAD_ATTR 3 (closing)
    # 000048  POP_JUMP_IF_FALSE 31 (to 62)
    # 000050  LOAD_FAST 0 (conn)
    # 000052  LOAD_METHOD 4 (lost)
    # 000054  CALL_METHOD 0
    # 000056  POP_TOP
    # 000058  LOAD_CONST 0 (None)
    # 000060  RETURN_VALUE
    # 000062  LOAD_FAST 0 (conn)
    # 000064  LOAD_ATTR 5 (eof)
    # 000066  POP_JUMP_IF_FALSE 42 (to 84)
    # 000068  LOAD_FAST 1 (sock)
    # 000070  LOAD_METHOD 6 (shutdown)
    # 000072  CALL_METHOD 0
    # 000074  POP_TOP
    # 000076  LOAD_CONST 0 (None)
    # 000078  RETURN_VALUE
    # 000080  LOAD_CONST 0 (None)
    # 000082  RETURN_VALUE
    # 000084  LOAD_CONST 0 (None)
    # 000086  RETURN_VALUE
def return_in_with(lock, items):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.10, first line 29; 78 code bytes
    # 000000  LOAD_FAST 0 (lock)
    # 000002  SETUP_WITH 27 (to 58)
    # 000004  POP_TOP
    # 000006  LOAD_FAST 1 (items)
    # 000008  GET_ITER
    # 000010  FOR_ITER 15 (to 42)
    # 000012  STORE_FAST 2 (item)
    # 000014  LOAD_FAST 2 (item)
    # 000016  POP_JUMP_IF_FALSE 20 (to 40)
    # 000018  LOAD_FAST 2 (item)
    # 000020  ROT_TWO
    # 000022  POP_TOP
    # 000024  POP_BLOCK
    # 000026  ROT_TWO
    # 000028  LOAD_CONST 0 (None)
    # 000030  DUP_TOP
    # 000032  DUP_TOP
    # 000034  CALL_FUNCTION 3
    # 000036  POP_TOP
    # 000038  RETURN_VALUE
    # 000040  JUMP_ABSOLUTE 5 (to 10)
    # 000042  POP_BLOCK
    # 000044  LOAD_CONST 0 (None)
    # 000046  DUP_TOP
    # 000048  DUP_TOP
    # 000050  CALL_FUNCTION 3
    # 000052  POP_TOP
    # 000054  LOAD_CONST 0 (None)
    # 000056  RETURN_VALUE
    # 000058  WITH_EXCEPT_START
    # 000060  POP_JUMP_IF_TRUE 32 (to 64)
    # 000062  RERAISE 1
    # 000064  POP_TOP
    # 000066  POP_TOP
    # 000068  POP_TOP
    # 000070  POP_EXCEPT
    # 000072  POP_TOP
    # 000074  LOAD_CONST 0 (None)
    # 000076  RETURN_VALUE
def try_finally_after_tests(stream):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # redirected terminal exit copies need the implicit-return spelling
    ...
    # CPython 3.10, first line 36; 62 code bytes
    # 000000  LOAD_FAST 0 (stream)
    # 000002  LOAD_ATTR 0 (raw)
    # 000004  LOAD_CONST 0 (None)
    # 000006  IS_OP 1
    # 000008  POP_JUMP_IF_FALSE 27 (to 54)
    # 000010  LOAD_FAST 0 (stream)
    # 000012  LOAD_ATTR 1 (closed)
    # 000014  POP_JUMP_IF_TRUE 29 (to 58)
    # 000016  SETUP_FINALLY 12 (to 42)
    # 000018  LOAD_FAST 0 (stream)
    # 000020  LOAD_METHOD 2 (flush)
    # 000022  CALL_METHOD 0
    # 000024  POP_TOP
    # 000026  POP_BLOCK
    # 000028  LOAD_FAST 0 (stream)
    # 000030  LOAD_ATTR 0 (raw)
    # 000032  LOAD_METHOD 3 (close)
    # 000034  CALL_METHOD 0
    # 000036  POP_TOP
    # 000038  LOAD_CONST 0 (None)
    # 000040  RETURN_VALUE
    # 000042  LOAD_FAST 0 (stream)
    # 000044  LOAD_ATTR 0 (raw)
    # 000046  LOAD_METHOD 3 (close)
    # 000048  CALL_METHOD 0
    # 000050  POP_TOP
    # 000052  RERAISE 0
    # 000054  LOAD_CONST 0 (None)
    # 000056  RETURN_VALUE
    # 000058  LOAD_CONST 0 (None)
    # 000060  RETURN_VALUE
def return_from_inner_loop(rows):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.10, first line 44; 66 code bytes
    # 000000  SETUP_FINALLY 22 (to 46)
    # 000002  LOAD_FAST 0 (rows)
    # 000004  GET_ITER
    # 000006  FOR_ITER 16 (to 40)
    # 000008  STORE_FAST 1 (row)
    # 000010  LOAD_FAST 1 (row)
    # 000012  GET_ITER
    # 000014  FOR_ITER 11 (to 38)
    # 000016  STORE_FAST 2 (cell)
    # 000018  LOAD_FAST 2 (cell)
    # 000020  POP_JUMP_IF_FALSE 18 (to 36)
    # 000022  LOAD_FAST 2 (cell)
    # 000024  ROT_TWO
    # 000026  POP_TOP
    # 000028  ROT_TWO
    # 000030  POP_TOP
    # 000032  POP_BLOCK
    # 000034  RETURN_VALUE
    # 000036  JUMP_ABSOLUTE 7 (to 14)
    # 000038  JUMP_ABSOLUTE 3 (to 6)
    # 000040  POP_BLOCK
    # 000042  LOAD_CONST 0 (None)
    # 000044  RETURN_VALUE
    # 000046  DUP_TOP
    # 000048  LOAD_GLOBAL 0 (IndexError)
    # 000050  JUMP_IF_NOT_EXC_MATCH 32 (to 64)
    # 000052  POP_TOP
    # 000054  POP_TOP
    # 000056  POP_TOP
    # 000058  POP_EXCEPT
    # 000060  LOAD_CONST 0 (None)
    # 000062  RETURN_VALUE
    # 000064  RERAISE 0
def read_zones(source, zones):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 54; 110 code bytes
    # 000000  SETUP_FINALLY 42 (to 86)
    # 000002  LOAD_FAST 0 (source)
    # 000004  LOAD_METHOD 0 (open)
    # 000006  LOAD_CONST 1 (r)
    # 000008  CALL_METHOD 1
    # 000010  SETUP_WITH 26 (to 64)
    # 000012  STORE_FAST 2 (f)
    # 000014  LOAD_FAST 2 (f)
    # 000016  GET_ITER
    # 000018  FOR_ITER 13 (to 46)
    # 000020  STORE_FAST 3 (zone)
    # 000022  LOAD_FAST 3 (zone)
    # 000024  LOAD_METHOD 1 (strip)
    # 000026  CALL_METHOD 0
    # 000028  STORE_FAST 3 (zone)
    # 000030  LOAD_FAST 3 (zone)
    # 000032  POP_JUMP_IF_FALSE 22 (to 44)
    # 000034  LOAD_FAST 1 (zones)
    # 000036  LOAD_METHOD 2 (add)
    # 000038  LOAD_FAST 3 (zone)
    # 000040  CALL_METHOD 1
    # 000042  POP_TOP
    # 000044  JUMP_ABSOLUTE 9 (to 18)
    # 000046  POP_BLOCK
    # 000048  LOAD_CONST 0 (None)
    # 000050  DUP_TOP
    # 000052  DUP_TOP
    # 000054  CALL_FUNCTION 3
    # 000056  POP_TOP
    # 000058  POP_BLOCK
    # 000060  LOAD_FAST 1 (zones)
    # 000062  RETURN_VALUE
    # 000064  WITH_EXCEPT_START
    # 000066  POP_JUMP_IF_TRUE 35 (to 70)
    # 000068  RERAISE 1
    # 000070  POP_TOP
    # 000072  POP_TOP
    # 000074  POP_TOP
    # 000076  POP_EXCEPT
    # 000078  POP_TOP
    # 000080  POP_BLOCK
    # 000082  LOAD_FAST 1 (zones)
    # 000084  RETURN_VALUE
    # 000086  DUP_TOP
    # 000088  LOAD_GLOBAL 3 (ImportError)
    # 000090  LOAD_GLOBAL 4 (FileNotFoundError)
    # 000092  BUILD_TUPLE 2
    # 000094  JUMP_IF_NOT_EXC_MATCH 54 (to 108)
    # 000096  POP_TOP
    # 000098  POP_TOP
    # 000100  POP_TOP
    # 000102  POP_EXCEPT
    # 000104  LOAD_FAST 1 (zones)
    # 000106  RETURN_VALUE
    # 000108  RERAISE 0
