# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K89: an if/else that ends a loop body; a nested arm\'s exit reaches the loop\x0alatch one hop early (3.6-3.9 peephole threading).'
def scan(items, check, log, deep, flat):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy handler latch may be a threaded else exit without explicit continue cleanup
    ...
    # CPython 3.9, first line 7; 106 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 96 (to 102) | 000006  STORE_FAST 5 (item) | 000008  LOAD_FAST 1 (check) | 000010  LOAD_FAST 5 (item) | 000012  CALL_FUNCTION 1 | 000014  POP_JUMP_IF_FALSE 52 (to 52) | 000016  LOAD_FAST 2 (log) | 000018  LOAD_CONST 1 (1) | 000020  CALL_FUNCTION 1 | 000022  POP_TOP | 000024  LOAD_FAST 3 (deep) | 000026  POP_JUMP_IF_TRUE 32 (to 32) | 000028  LOAD_FAST 4 (flat) | 000030  POP_JUMP_IF_FALSE 42 (to 42) | 000032  LOAD_FAST 2 (log) | 000034  LOAD_CONST 2 (2) | 000036  CALL_FUNCTION 1 | 000038  POP_TOP | 000040  JUMP_ABSOLUTE 100 (to 100) | 000042  LOAD_FAST 2 (log) | 000044  LOAD_CONST 3 (3) | 000046  CALL_FUNCTION 1 | 000048  POP_TOP | 000050  JUMP_ABSOLUTE 4 (to 4) | 000052  LOAD_FAST 2 (log) | 000054  LOAD_CONST 4 (4) | 000056  CALL_FUNCTION 1 | 000058  POP_TOP | 000060  SETUP_FINALLY 12 (to 74) | 000062  LOAD_FAST 2 (log) | 000064  LOAD_FAST 5 (item) | 000066  CALL_FUNCTION 1 | 000068  POP_TOP | 000070  POP_BLOCK | 000072  JUMP_ABSOLUTE 4 (to 4) | 000074  DUP_TOP | 000076  LOAD_GLOBAL 0 (OSError) | 000078  JUMP_IF_NOT_EXC_MATCH 98 (to 98) | 000080  POP_TOP | 000082  POP_TOP | 000084  POP_TOP | 000086  LOAD_FAST 2 (log) | 000088  LOAD_CONST 5 (5) | 000090  CALL_FUNCTION 1 | 000092  POP_TOP | 000094  POP_EXCEPT | 000096  JUMP_ABSOLUTE 4 (to 4) | 000098  RERAISE | 000100  JUMP_ABSOLUTE 4 (to 4) | 000102  LOAD_CONST 0 (None) | 000104  RETURN_VALUE | 
def scan_plain(items, check, log, deep):
    for item in items:
        if check(item):
            if deep:
                log(2)
            else:
                log(3)
        else:
            log(4)
    return None
def scan_nested_loop(items, check, log, deep):
    for item in items:
        if check(item):
            if deep:
                log(2)
            else:
                log(3)
        else:
            for part in item:
                log(part)
    return None
def poll(queue, check, log, deep):
    while queue:
        if check(queue):
            if deep:
                log(2)
        else:
            while deep:
                log(deep)
    return None
def scan_handler(items, check, log, deep):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # legacy handler latch may be a threaded else exit without explicit continue cleanup
    ...
    # CPython 3.9, first line 56; 90 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 80 (to 86) | 000006  STORE_FAST 4 (item) | 000008  LOAD_FAST 1 (check) | 000010  LOAD_FAST 4 (item) | 000012  CALL_FUNCTION 1 | 000014  POP_JUMP_IF_FALSE 40 (to 40) | 000016  LOAD_FAST 3 (deep) | 000018  POP_JUMP_IF_FALSE 30 (to 30) | 000020  LOAD_FAST 2 (log) | 000022  LOAD_CONST 1 (2) | 000024  CALL_FUNCTION 1 | 000026  POP_TOP | 000028  JUMP_ABSOLUTE 84 (to 84) | 000030  LOAD_FAST 2 (log) | 000032  LOAD_CONST 2 (3) | 000034  CALL_FUNCTION 1 | 000036  POP_TOP | 000038  JUMP_ABSOLUTE 4 (to 4) | 000040  SETUP_FINALLY 12 (to 54) | 000042  LOAD_FAST 2 (log) | 000044  LOAD_FAST 4 (item) | 000046  CALL_FUNCTION 1 | 000048  POP_TOP | 000050  POP_BLOCK | 000052  JUMP_ABSOLUTE 4 (to 4) | 000054  DUP_TOP | 000056  LOAD_GLOBAL 0 (OSError) | 000058  LOAD_GLOBAL 1 (ValueError) | 000060  BUILD_TUPLE 2 | 000062  JUMP_IF_NOT_EXC_MATCH 82 (to 82) | 000064  POP_TOP | 000066  POP_TOP | 000068  POP_TOP | 000070  LOAD_FAST 2 (log) | 000072  LOAD_CONST 3 (5) | 000074  CALL_FUNCTION 1 | 000076  POP_TOP | 000078  POP_EXCEPT | 000080  JUMP_ABSOLUTE 4 (to 4) | 000082  RERAISE | 000084  JUMP_ABSOLUTE 4 (to 4) | 000086  LOAD_CONST 0 (None) | 000088  RETURN_VALUE | 
def scan_any(items, check, log, deep, flat):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # legacy handler latch may be a threaded else exit without explicit continue cleanup
    ...
    # CPython 3.9, first line 70; 80 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 70 (to 76) | 000006  STORE_FAST 5 (item) | 000008  LOAD_FAST 1 (check) | 000010  LOAD_FAST 5 (item) | 000012  CALL_FUNCTION 1 | 000014  POP_JUMP_IF_FALSE 34 (to 34) | 000016  LOAD_FAST 3 (deep) | 000018  POP_JUMP_IF_TRUE 24 (to 24) | 000020  LOAD_FAST 4 (flat) | 000022  POP_JUMP_IF_FALSE 74 (to 74) | 000024  LOAD_FAST 2 (log) | 000026  LOAD_CONST 1 (2) | 000028  CALL_FUNCTION 1 | 000030  POP_TOP | 000032  JUMP_ABSOLUTE 4 (to 4) | 000034  SETUP_FINALLY 12 (to 48) | 000036  LOAD_FAST 2 (log) | 000038  LOAD_FAST 5 (item) | 000040  CALL_FUNCTION 1 | 000042  POP_TOP | 000044  POP_BLOCK | 000046  JUMP_ABSOLUTE 4 (to 4) | 000048  DUP_TOP | 000050  LOAD_GLOBAL 0 (OSError) | 000052  JUMP_IF_NOT_EXC_MATCH 72 (to 72) | 000054  POP_TOP | 000056  POP_TOP | 000058  POP_TOP | 000060  LOAD_FAST 2 (log) | 000062  LOAD_CONST 2 (5) | 000064  CALL_FUNCTION 1 | 000066  POP_TOP | 000068  POP_EXCEPT | 000070  JUMP_ABSOLUTE 4 (to 4) | 000072  RERAISE | 000074  JUMP_ABSOLUTE 4 (to 4) | 000076  LOAD_CONST 0 (None) | 000078  RETURN_VALUE | 
