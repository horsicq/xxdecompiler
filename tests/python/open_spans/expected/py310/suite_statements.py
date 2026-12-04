# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Whole statements inside one protected suite.'
def quit_session(link, expected):
    try:
        code, message = link.command('QUIT')
        if code != expected:
            raise ValueError(code, message)
    except KeyError:
        pass
    finally:
        link.close()
def take_slot(pool, wait, patience, clock):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 17; 208 code bytes
    # 000000  LOAD_FAST 1 (wait)
    # 000002  POP_JUMP_IF_TRUE 10 (to 20)
    # 000004  LOAD_FAST 2 (patience)
    # 000006  LOAD_CONST 0 (None)
    # 000008  IS_OP 1
    # 000010  POP_JUMP_IF_FALSE 10 (to 20)
    # 000012  LOAD_GLOBAL 0 (ValueError)
    # 000014  LOAD_CONST 1 (patience needs a waiting caller)
    # 000016  CALL_FUNCTION 1
    # 000018  RAISE_VARARGS 1
    # 000020  LOAD_CONST 2 (False)
    # 000022  STORE_FAST 4 (taken)
    # 000024  LOAD_CONST 0 (None)
    # 000026  STORE_FAST 5 (deadline)
    # 000028  LOAD_FAST 0 (pool)
    # 000030  LOAD_ATTR 1 (guard)
    # 000032  SETUP_WITH 77 (to 188)
    # 000034  POP_TOP
    # 000036  LOAD_FAST 0 (pool)
    # 000038  LOAD_ATTR 2 (free)
    # 000040  LOAD_CONST 3 (0)
    # 000042  COMPARE_OP 2 (==)
    # 000044  POP_JUMP_IF_FALSE 61 (to 122)
    # 000046  LOAD_FAST 1 (wait)
    # 000048  POP_JUMP_IF_TRUE 26 (to 52)
    # 000050  JUMP_FORWARD 52 (to 156)
    # 000052  LOAD_FAST 2 (patience)
    # 000054  LOAD_CONST 0 (None)
    # 000056  IS_OP 1
    # 000058  POP_JUMP_IF_FALSE 50 (to 100)
    # 000060  LOAD_FAST 5 (deadline)
    # 000062  LOAD_CONST 0 (None)
    # 000064  IS_OP 0
    # 000066  POP_JUMP_IF_FALSE 40 (to 80)
    # 000068  LOAD_FAST 3 (clock)
    # 000070  CALL_FUNCTION 0
    # 000072  LOAD_FAST 2 (patience)
    # 000074  BINARY_ADD
    # 000076  STORE_FAST 5 (deadline)
    # 000078  JUMP_FORWARD 10 (to 100)
    # 000080  LOAD_FAST 5 (deadline)
    # 000082  LOAD_FAST 3 (clock)
    # 000084  CALL_FUNCTION 0
    # 000086  BINARY_SUBTRACT
    # 000088  STORE_FAST 2 (patience)
    # 000090  LOAD_FAST 2 (patience)
    # 000092  LOAD_CONST 3 (0)
    # 000094  COMPARE_OP 1 (<=)
    # 000096  POP_JUMP_IF_FALSE 50 (to 100)
    # 000098  JUMP_FORWARD 36 (to 172)
    # 000100  LOAD_FAST 0 (pool)
    # 000102  LOAD_ATTR 1 (guard)
    # 000104  LOAD_METHOD 3 (wait)
    # 000106  LOAD_FAST 2 (patience)
    # 000108  CALL_METHOD 1
    # 000110  POP_TOP
    # 000112  LOAD_FAST 0 (pool)
    # 000114  LOAD_ATTR 2 (free)
    # 000116  LOAD_CONST 3 (0)
    # 000118  COMPARE_OP 2 (==)
    # 000120  POP_JUMP_IF_TRUE 23 (to 46)
    # 000122  LOAD_FAST 0 (pool)
    # 000124  DUP_TOP
    # 000126  LOAD_ATTR 2 (free)
    # 000128  LOAD_CONST 4 (1)
    # 000130  INPLACE_SUBTRACT
    # 000132  ROT_TWO
    # 000134  STORE_ATTR 2 (free)
    # 000136  LOAD_CONST 5 (True)
    # 000138  STORE_FAST 4 (taken)
    # 000140  POP_BLOCK
    # 000142  LOAD_CONST 0 (None)
    # 000144  DUP_TOP
    # 000146  DUP_TOP
    # 000148  CALL_FUNCTION 3
    # 000150  POP_TOP
    # 000152  LOAD_FAST 4 (taken)
    # 000154  RETURN_VALUE
    # 000156  POP_BLOCK
    # 000158  LOAD_CONST 0 (None)
    # 000160  DUP_TOP
    # 000162  DUP_TOP
    # 000164  CALL_FUNCTION 3
    # 000166  POP_TOP
    # 000168  LOAD_FAST 4 (taken)
    # 000170  RETURN_VALUE
    # 000172  POP_BLOCK
    # 000174  LOAD_CONST 0 (None)
    # 000176  DUP_TOP
    # 000178  DUP_TOP
    # 000180  CALL_FUNCTION 3
    # 000182  POP_TOP
    # 000184  LOAD_FAST 4 (taken)
    # 000186  RETURN_VALUE
    # 000188  WITH_EXCEPT_START
    # 000190  POP_JUMP_IF_TRUE 97 (to 194)
    # 000192  RERAISE 1
    # 000194  POP_TOP
    # 000196  POP_TOP
    # 000198  POP_TOP
    # 000200  POP_EXCEPT
    # 000202  POP_TOP
    # 000204  LOAD_FAST 4 (taken)
    # 000206  RETURN_VALUE
def copy_lines(channel, command, sink, limit, verbose):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 40; 256 code bytes
    # 000000  LOAD_FAST 0 (channel)
    # 000002  LOAD_METHOD 0 (transfer)
    # 000004  LOAD_FAST 1 (command)
    # 000006  CALL_METHOD 1
    # 000008  SETUP_WITH 111 (to 232)
    # 000010  STORE_FAST 5 (stream)
    # 000012  NOP
    # 000014  LOAD_FAST 5 (stream)
    # 000016  LOAD_METHOD 1 (readline)
    # 000018  LOAD_FAST 3 (limit)
    # 000020  LOAD_CONST 1 (1)
    # 000022  BINARY_ADD
    # 000024  CALL_METHOD 1
    # 000026  STORE_FAST 6 (line)
    # 000028  LOAD_GLOBAL 2 (len)
    # 000030  LOAD_FAST 6 (line)
    # 000032  CALL_FUNCTION 1
    # 000034  LOAD_FAST 3 (limit)
    # 000036  COMPARE_OP 4 (>)
    # 000038  POP_JUMP_IF_FALSE 24 (to 48)
    # 000040  LOAD_GLOBAL 3 (ValueError)
    # 000042  LOAD_CONST 2 (line too long)
    # 000044  CALL_FUNCTION 1
    # 000046  RAISE_VARARGS 1
    # 000048  LOAD_FAST 4 (verbose)
    # 000050  LOAD_CONST 3 (2)
    # 000052  COMPARE_OP 4 (>)
    # 000054  POP_JUMP_IF_FALSE 33 (to 66)
    # 000056  LOAD_FAST 2 (sink)
    # 000058  LOAD_METHOD 4 (note)
    # 000060  LOAD_FAST 6 (line)
    # 000062  CALL_METHOD 1
    # 000064  POP_TOP
    # 000066  LOAD_FAST 6 (line)
    # 000068  POP_JUMP_IF_TRUE 36 (to 72)
    # 000070  JUMP_FORWARD 35 (to 142)
    # 000072  LOAD_FAST 6 (line)
    # 000074  LOAD_CONST 4 (-2)
    # 000076  LOAD_CONST 0 (None)
    # 000078  BUILD_SLICE 2
    # 000080  BINARY_SUBSCR
    # 000082  LOAD_CONST 5 (\x0d\x0a)
    # 000084  COMPARE_OP 2 (==)
    # 000086  POP_JUMP_IF_FALSE 51 (to 102)
    # 000088  LOAD_FAST 6 (line)
    # 000090  LOAD_CONST 0 (None)
    # 000092  LOAD_CONST 4 (-2)
    # 000094  BUILD_SLICE 2
    # 000096  BINARY_SUBSCR
    # 000098  STORE_FAST 6 (line)
    # 000100  JUMP_FORWARD 14 (to 130)
    # 000102  LOAD_FAST 6 (line)
    # 000104  LOAD_CONST 6 (-1)
    # 000106  LOAD_CONST 0 (None)
    # 000108  BUILD_SLICE 2
    # 000110  BINARY_SUBSCR
    # 000112  LOAD_CONST 7 (\x0a)
    # 000114  COMPARE_OP 2 (==)
    # 000116  POP_JUMP_IF_FALSE 65 (to 130)
    # 000118  LOAD_FAST 6 (line)
    # 000120  LOAD_CONST 0 (None)
    # 000122  LOAD_CONST 6 (-1)
    # 000124  BUILD_SLICE 2
    # 000126  BINARY_SUBSCR
    # 000128  STORE_FAST 6 (line)
    # 000130  LOAD_FAST 2 (sink)
    # 000132  LOAD_METHOD 5 (accept)
    # 000134  LOAD_FAST 6 (line)
    # 000136  CALL_METHOD 1
    # 000138  POP_TOP
    # 000140  JUMP_ABSOLUTE 7 (to 14)
    # 000142  LOAD_FAST 0 (channel)
    # 000144  LOAD_ATTR 6 (secure)
    # 000146  LOAD_CONST 0 (None)
    # 000148  IS_OP 1
    # 000150  POP_JUMP_IF_FALSE 96 (to 192)
    # 000152  LOAD_GLOBAL 7 (isinstance)
    # 000154  LOAD_FAST 5 (stream)
    # 000156  LOAD_FAST 0 (channel)
    # 000158  LOAD_ATTR 6 (secure)
    # 000160  CALL_FUNCTION 2
    # 000162  POP_JUMP_IF_FALSE 106 (to 212)
    # 000164  LOAD_FAST 5 (stream)
    # 000166  LOAD_METHOD 8 (unwrap)
    # 000168  CALL_METHOD 0
    # 000170  POP_TOP
    # 000172  POP_BLOCK
    # 000174  LOAD_CONST 0 (None)
    # 000176  DUP_TOP
    # 000178  DUP_TOP
    # 000180  CALL_FUNCTION 3
    # 000182  POP_TOP
    # 000184  LOAD_FAST 0 (channel)
    # 000186  LOAD_METHOD 9 (reply)
    # 000188  CALL_METHOD 0
    # 000190  RETURN_VALUE
    # 000192  POP_BLOCK
    # 000194  LOAD_CONST 0 (None)
    # 000196  DUP_TOP
    # 000198  DUP_TOP
    # 000200  CALL_FUNCTION 3
    # 000202  POP_TOP
    # 000204  LOAD_FAST 0 (channel)
    # 000206  LOAD_METHOD 9 (reply)
    # 000208  CALL_METHOD 0
    # 000210  RETURN_VALUE
    # 000212  POP_BLOCK
    # 000214  LOAD_CONST 0 (None)
    # 000216  DUP_TOP
    # 000218  DUP_TOP
    # 000220  CALL_FUNCTION 3
    # 000222  POP_TOP
    # 000224  LOAD_FAST 0 (channel)
    # 000226  LOAD_METHOD 9 (reply)
    # 000228  CALL_METHOD 0
    # 000230  RETURN_VALUE
    # 000232  WITH_EXCEPT_START
    # 000234  POP_JUMP_IF_TRUE 119 (to 238)
    # 000236  RERAISE 1
    # 000238  POP_TOP
    # 000240  POP_TOP
    # 000242  POP_TOP
    # 000244  POP_EXCEPT
    # 000246  POP_TOP
    # 000248  LOAD_FAST 0 (channel)
    # 000250  LOAD_METHOD 9 (reply)
    # 000252  CALL_METHOD 0
    # 000254  RETURN_VALUE
def join_parts(first, rest, separators, colon):
    try:
        if not rest:
            first[:0] + separators
        drive, path = first.split(colon)
        for part in rest:
            head, tail = part.split(colon)
            if tail and tail[0] in separators:
                if head or not drive:
                    drive = head
                path = tail
                continue
            if head and head != drive:
                if head.lower() != drive.lower():
                    drive = head
                    path = tail
                    continue
                drive = head
            if path and path[-1] not in separators:
                path = path + separators[0]
            path = path + tail
        return drive + path
    except (TypeError, AttributeError):
        first.explain(rest)
        raise
