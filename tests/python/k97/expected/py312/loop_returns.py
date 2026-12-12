# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K97 fixture: `return value` from a for loop that runs inside a try statement.'
def first_match(items, wanted):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # protected suite has unproven line-dependent loop-jump coverage
    ...
    # CPython 3.12, first line 6; 88 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (items)
    # 000006  GET_ITER
    # 000008  FOR_ITER 21 (to 54)
    # 000012  STORE_FAST 2 (item)
    # 000014  LOAD_FAST 2 (item)
    # 000016  LOAD_ATTR 0 (name)
    # 000036  LOAD_FAST 1 (wanted)
    # 000038  COMPARE_OP 40 (==)
    # 000042  POP_JUMP_IF_TRUE 1 (to 46)
    # 000044  JUMP_BACKWARD 19 (to 8)
    # 000046  LOAD_FAST 2 (item)
    # 000048  SWAP 2
    # 000050  POP_TOP
    # 000052  RETURN_VALUE
    # 000054  END_FOR
    # 000056  RETURN_CONST 0 (None)
    # 000058  PUSH_EXC_INFO
    # 000060  LOAD_GLOBAL 2 (AttributeError)
    # 000070  CHECK_EXC_MATCH
    # 000072  POP_JUMP_IF_FALSE 3 (to 80)
    # 000074  POP_TOP
    # 000076  POP_EXCEPT
    # 000078  RETURN_CONST 0 (None)
    # 000080  RERAISE 0
    # 000082  COPY 3
    # 000084  POP_EXCEPT
    # 000086  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 14 1d 00 97 03 1d 00 9b 01 1d 00 9d 09 29 03
    # exception bytes +16: a8 01 29 03
def first_ready(jobs):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # protected suite has unproven line-dependent loop-jump coverage
    ...
    # CPython 3.12, first line 15; 168 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (jobs)
    # 000006  GET_ITER
    # 000008  FOR_ITER 38 (to 88)
    # 000012  STORE_FAST 1 (job)
    # 000014  LOAD_FAST 1 (job)
    # 000016  LOAD_ATTR 1 (NULL|self + ready)
    # 000036  CALL 0
    # 000044  POP_JUMP_IF_TRUE 1 (to 48)
    # 000046  JUMP_BACKWARD 20 (to 8)
    # 000048  LOAD_FAST 1 (job)
    # 000050  SWAP 2
    # 000052  POP_TOP
    # 000054  LOAD_FAST 0 (jobs)
    # 000056  LOAD_ATTR 3 (NULL|self + close)
    # 000076  CALL 0
    # 000084  POP_TOP
    # 000086  RETURN_VALUE
    # 000088  END_FOR
    # 000090  NOP
    # 000092  LOAD_FAST 0 (jobs)
    # 000094  LOAD_ATTR 3 (NULL|self + close)
    # 000114  CALL 0
    # 000122  POP_TOP
    # 000124  RETURN_CONST 0 (None)
    # 000126  PUSH_EXC_INFO
    # 000128  LOAD_FAST 0 (jobs)
    # 000130  LOAD_ATTR 3 (NULL|self + close)
    # 000150  CALL 0
    # 000158  POP_TOP
    # 000160  RERAISE 0
    # 000162  COPY 3
    # 000164  POP_EXCEPT
    # 000166  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 82 15 3f 00 98 03 3f 00 ac 01 3f 00 bf 12 41 11
    # exception bytes +16: 03
def lookup(table, keys):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # protected suite has unproven line-dependent loop-jump coverage
    ...
    # CPython 3.12, first line 24; 120 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 1 (keys)
    # 000006  GET_ITER
    # 000008  FOR_ITER 25 (to 62)
    # 000012  STORE_FAST 2 (key)
    # 000014  LOAD_FAST 0 (table)
    # 000016  LOAD_ATTR 1 (NULL|self + get)
    # 000036  LOAD_FAST 2 (key)
    # 000038  CALL 1
    # 000046  STORE_FAST 3 (value)
    # 000048  LOAD_FAST 3 (value)
    # 000050  POP_JUMP_IF_NOT_NONE 1 (to 54)
    # 000052  JUMP_BACKWARD 23 (to 8)
    # 000054  LOAD_FAST 3 (value)
    # 000056  SWAP 2
    # 000058  POP_TOP
    # 000060  RETURN_VALUE
    # 000062  END_FOR
    # 000064  NOP
    # 000066  LOAD_FAST 0 (table)
    # 000068  LOAD_ATTR 4 (default)
    # 000088  RETURN_VALUE
    # 000090  PUSH_EXC_INFO
    # 000092  LOAD_GLOBAL 2 (TypeError)
    # 000102  CHECK_EXC_MATCH
    # 000104  POP_JUMP_IF_FALSE 3 (to 112)
    # 000106  POP_TOP
    # 000108  POP_EXCEPT
    # 000110  RETURN_CONST 0 (None)
    # 000112  RERAISE 0
    # 000114  COPY 3
    # 000116  POP_EXCEPT
    # 000118  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 18 2d 00 9b 03 2d 00 9f 01 2d 00 ad 09 39 03
    # exception bytes +16: b8 01 39 03
def find_line(lines, prefix, log):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # protected suite has unproven line-dependent loop-jump coverage
    ...
    # CPython 3.12, first line 35; 156 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 2 (log)
    # 000004  LOAD_ATTR 1 (NULL|self + start)
    # 000024  CALL 0
    # 000032  POP_TOP
    # 000034  NOP
    # 000036  LOAD_FAST 0 (lines)
    # 000038  GET_ITER
    # 000040  FOR_ITER 23 (to 90)
    # 000044  STORE_FAST 3 (line)
    # 000046  LOAD_FAST 3 (line)
    # 000048  LOAD_ATTR 3 (NULL|self + startswith)
    # 000068  LOAD_FAST 1 (prefix)
    # 000070  CALL 1
    # 000078  POP_JUMP_IF_TRUE 1 (to 82)
    # 000080  JUMP_BACKWARD 21 (to 40)
    # 000082  LOAD_FAST 3 (line)
    # 000084  SWAP 2
    # 000086  POP_TOP
    # 000088  RETURN_VALUE
    # 000090  END_FOR
    # 000092  RETURN_CONST 0 (None)
    # 000094  PUSH_EXC_INFO
    # 000096  LOAD_GLOBAL 4 (UnicodeError)
    # 000106  CHECK_EXC_MATCH
    # 000108  POP_JUMP_IF_FALSE 19 (to 148)
    # 000110  POP_TOP
    # 000112  LOAD_FAST 2 (log)
    # 000114  LOAD_ATTR 7 (NULL|self + error)
    # 000134  CALL 0
    # 000142  POP_TOP
    # 000144  POP_EXCEPT
    # 000146  RETURN_CONST 0 (None)
    # 000148  RERAISE 0
    # 000150  COPY 3
    # 000152  POP_EXCEPT
    # 000154  RERAISE 1
    # exception table: 23 encoded bytes (validated)
    # exception bytes +0: 92 16 2f 00 a9 03 2f 00 ad 01 2f 00 af 19 41 0b
    # exception bytes +16: 03 c1 0a 01 41 0b 03
