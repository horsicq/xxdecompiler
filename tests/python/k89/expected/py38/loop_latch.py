# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K89: an if/else that ends a loop body; a nested arm\'s exit reaches the loop\x0alatch one hop early (3.6-3.9 peephole threading).'
def scan(items, check, log, deep, flat):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy handler latch may be a threaded else exit without explicit continue cleanup
    ...
    # CPython 3.8, first line 7; 108 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 98 (to 104) | 000006  STORE_FAST 5 (item) | 000008  LOAD_FAST 1 (check) | 000010  LOAD_FAST 5 (item) | 000012  CALL_FUNCTION 1 | 000014  POP_JUMP_IF_FALSE 52 (to 52) | 000016  LOAD_FAST 2 (log) | 000018  LOAD_CONST 1 (1) | 000020  CALL_FUNCTION 1 | 000022  POP_TOP | 000024  LOAD_FAST 3 (deep) | 000026  POP_JUMP_IF_TRUE 32 (to 32) | 000028  LOAD_FAST 4 (flat) | 000030  POP_JUMP_IF_FALSE 42 (to 42) | 000032  LOAD_FAST 2 (log) | 000034  LOAD_CONST 2 (2) | 000036  CALL_FUNCTION 1 | 000038  POP_TOP | 000040  JUMP_ABSOLUTE 102 (to 102) | 000042  LOAD_FAST 2 (log) | 000044  LOAD_CONST 3 (3) | 000046  CALL_FUNCTION 1 | 000048  POP_TOP | 000050  JUMP_ABSOLUTE 4 (to 4) | 000052  LOAD_FAST 2 (log) | 000054  LOAD_CONST 4 (4) | 000056  CALL_FUNCTION 1 | 000058  POP_TOP | 000060  SETUP_FINALLY 12 (to 74) | 000062  LOAD_FAST 2 (log) | 000064  LOAD_FAST 5 (item) | 000066  CALL_FUNCTION 1 | 000068  POP_TOP | 000070  POP_BLOCK | 000072  JUMP_ABSOLUTE 4 (to 4) | 000074  DUP_TOP | 000076  LOAD_GLOBAL 0 (OSError) | 000078  COMPARE_OP 10 (exception match) | 000080  POP_JUMP_IF_FALSE 100 (to 100) | 000082  POP_TOP | 000084  POP_TOP | 000086  POP_TOP | 000088  LOAD_FAST 2 (log) | 000090  LOAD_CONST 5 (5) | 000092  CALL_FUNCTION 1 | 000094  POP_TOP | 000096  POP_EXCEPT | 000098  JUMP_ABSOLUTE 4 (to 4) | 000100  END_FINALLY | 000102  JUMP_ABSOLUTE 4 (to 4) | 000104  LOAD_CONST 0 (None) | 000106  RETURN_VALUE | 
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
    # CPython 3.8, first line 56; 92 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 82 (to 88) | 000006  STORE_FAST 4 (item) | 000008  LOAD_FAST 1 (check) | 000010  LOAD_FAST 4 (item) | 000012  CALL_FUNCTION 1 | 000014  POP_JUMP_IF_FALSE 40 (to 40) | 000016  LOAD_FAST 3 (deep) | 000018  POP_JUMP_IF_FALSE 30 (to 30) | 000020  LOAD_FAST 2 (log) | 000022  LOAD_CONST 1 (2) | 000024  CALL_FUNCTION 1 | 000026  POP_TOP | 000028  JUMP_ABSOLUTE 86 (to 86) | 000030  LOAD_FAST 2 (log) | 000032  LOAD_CONST 2 (3) | 000034  CALL_FUNCTION 1 | 000036  POP_TOP | 000038  JUMP_ABSOLUTE 4 (to 4) | 000040  SETUP_FINALLY 12 (to 54) | 000042  LOAD_FAST 2 (log) | 000044  LOAD_FAST 4 (item) | 000046  CALL_FUNCTION 1 | 000048  POP_TOP | 000050  POP_BLOCK | 000052  JUMP_ABSOLUTE 4 (to 4) | 000054  DUP_TOP | 000056  LOAD_GLOBAL 0 (OSError) | 000058  LOAD_GLOBAL 1 (ValueError) | 000060  BUILD_TUPLE 2 | 000062  COMPARE_OP 10 (exception match) | 000064  POP_JUMP_IF_FALSE 84 (to 84) | 000066  POP_TOP | 000068  POP_TOP | 000070  POP_TOP | 000072  LOAD_FAST 2 (log) | 000074  LOAD_CONST 3 (5) | 000076  CALL_FUNCTION 1 | 000078  POP_TOP | 000080  POP_EXCEPT | 000082  JUMP_ABSOLUTE 4 (to 4) | 000084  END_FINALLY | 000086  JUMP_ABSOLUTE 4 (to 4) | 000088  LOAD_CONST 0 (None) | 000090  RETURN_VALUE | 
def scan_any(items, check, log, deep, flat):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # legacy handler latch may be a threaded else exit without explicit continue cleanup
    ...
    # CPython 3.8, first line 70; 82 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 72 (to 78) | 000006  STORE_FAST 5 (item) | 000008  LOAD_FAST 1 (check) | 000010  LOAD_FAST 5 (item) | 000012  CALL_FUNCTION 1 | 000014  POP_JUMP_IF_FALSE 34 (to 34) | 000016  LOAD_FAST 3 (deep) | 000018  POP_JUMP_IF_TRUE 24 (to 24) | 000020  LOAD_FAST 4 (flat) | 000022  POP_JUMP_IF_FALSE 76 (to 76) | 000024  LOAD_FAST 2 (log) | 000026  LOAD_CONST 1 (2) | 000028  CALL_FUNCTION 1 | 000030  POP_TOP | 000032  JUMP_ABSOLUTE 4 (to 4) | 000034  SETUP_FINALLY 12 (to 48) | 000036  LOAD_FAST 2 (log) | 000038  LOAD_FAST 5 (item) | 000040  CALL_FUNCTION 1 | 000042  POP_TOP | 000044  POP_BLOCK | 000046  JUMP_ABSOLUTE 4 (to 4) | 000048  DUP_TOP | 000050  LOAD_GLOBAL 0 (OSError) | 000052  COMPARE_OP 10 (exception match) | 000054  POP_JUMP_IF_FALSE 74 (to 74) | 000056  POP_TOP | 000058  POP_TOP | 000060  POP_TOP | 000062  LOAD_FAST 2 (log) | 000064  LOAD_CONST 2 (5) | 000066  CALL_FUNCTION 1 | 000068  POP_TOP | 000070  POP_EXCEPT | 000072  JUMP_ABSOLUTE 4 (to 4) | 000074  END_FINALLY | 000076  JUMP_ABSOLUTE 4 (to 4) | 000078  LOAD_CONST 0 (None) | 000080  RETURN_VALUE | 
