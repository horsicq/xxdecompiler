# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K97 fixture: `return value` from a for loop that runs inside a try statement.'
def first_match(items, wanted):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # protected suite has unproven line-dependent loop-jump coverage
    ...
    # CPython 3.13, first line 6; 96 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (items)
    # 000006  GET_ITER
    # 000008  FOR_ITER 23 (to 58)
    # 000012  STORE_FAST 2 (item)
    # 000014  LOAD_FAST 2 (item)
    # 000016  LOAD_ATTR 0 (name)
    # 000036  LOAD_FAST 1 (wanted)
    # 000038  COMPARE_OP 88 (bool(==))
    # 000042  POP_JUMP_IF_TRUE 2 (to 50)
    # 000046  JUMP_BACKWARD 21 (to 8)
    # 000050  LOAD_FAST 2 (item)
    # 000052  SWAP 2
    # 000054  POP_TOP
    # 000056  RETURN_VALUE
    # 000058  END_FOR
    # 000060  POP_TOP
    # 000062  RETURN_CONST 0 (None)
    # 000064  PUSH_EXC_INFO
    # 000066  LOAD_GLOBAL 2 (AttributeError)
    # 000076  CHECK_EXC_MATCH
    # 000078  POP_JUMP_IF_FALSE 3 (to 88)
    # 000082  POP_TOP
    # 000084  POP_EXCEPT
    # 000086  RETURN_CONST 0 (None)
    # 000088  RERAISE 0
    # 000090  COPY 3
    # 000092  POP_EXCEPT
    # 000094  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 13 20 00 99 03 20 00 9d 02 20 00 a0 0a 2d 03
    # exception bytes +16: ac 01 2d 03
def first_ready(jobs):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # protected suite has unproven line-dependent loop-jump coverage
    ...
    # CPython 3.13, first line 15; 180 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (jobs)
    # 000006  GET_ITER
    # 000008  FOR_ITER 44 (to 100)
    # 000012  STORE_FAST 1 (job)
    # 000014  LOAD_FAST 1 (job)
    # 000016  LOAD_ATTR 1 (ready + NULL|self)
    # 000036  CALL 0
    # 000044  TO_BOOL
    # 000052  POP_JUMP_IF_TRUE 2 (to 60)
    # 000056  JUMP_BACKWARD 26 (to 8)
    # 000060  LOAD_FAST 1 (job)
    # 000062  SWAP 2
    # 000064  POP_TOP
    # 000066  LOAD_FAST 0 (jobs)
    # 000068  LOAD_ATTR 3 (close + NULL|self)
    # 000088  CALL 0
    # 000096  POP_TOP
    # 000098  RETURN_VALUE
    # 000100  END_FOR
    # 000102  POP_TOP
    # 000104  LOAD_FAST 0 (jobs)
    # 000106  LOAD_ATTR 3 (close + NULL|self)
    # 000126  CALL 0
    # 000134  POP_TOP
    # 000136  RETURN_CONST 0 (None)
    # 000138  PUSH_EXC_INFO
    # 000140  LOAD_FAST 0 (jobs)
    # 000142  LOAD_ATTR 3 (close + NULL|self)
    # 000162  CALL 0
    # 000170  POP_TOP
    # 000172  RERAISE 0
    # 000174  COPY 3
    # 000176  POP_EXCEPT
    # 000178  RERAISE 1
    # exception table: 21 encoded bytes (validated)
    # exception bytes +0: 82 18 41 05 00 9e 03 41 05 00 b2 02 41 05 00 c1
    # exception bytes +16: 05 12 41 17 03
def lookup(table, keys):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # protected suite has unproven line-dependent loop-jump coverage
    ...
    # CPython 3.13, first line 24; 126 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 1 (keys)
    # 000006  GET_ITER
    # 000008  FOR_ITER 27 (to 66)
    # 000012  STORE_FAST 2 (key)
    # 000014  LOAD_FAST 0 (table)
    # 000016  LOAD_ATTR 1 (get + NULL|self)
    # 000036  LOAD_FAST 2 (key)
    # 000038  CALL 1
    # 000046  STORE_FAST 3 (value)
    # 000048  LOAD_FAST 3 (value)
    # 000050  POP_JUMP_IF_NOT_NONE 2 (to 58)
    # 000054  JUMP_BACKWARD 25 (to 8)
    # 000058  LOAD_FAST 3 (value)
    # 000060  SWAP 2
    # 000062  POP_TOP
    # 000064  RETURN_VALUE
    # 000066  END_FOR
    # 000068  POP_TOP
    # 000070  LOAD_FAST 0 (table)
    # 000072  LOAD_ATTR 4 (default)
    # 000092  RETURN_VALUE
    # 000094  PUSH_EXC_INFO
    # 000096  LOAD_GLOBAL 2 (TypeError)
    # 000106  CHECK_EXC_MATCH
    # 000108  POP_JUMP_IF_FALSE 3 (to 118)
    # 000112  POP_TOP
    # 000114  POP_EXCEPT
    # 000116  RETURN_CONST 0 (None)
    # 000118  RERAISE 0
    # 000120  COPY 3
    # 000122  POP_EXCEPT
    # 000124  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 17 2f 00 9d 03 2f 00 a1 02 2f 00 af 0a 3c 03
    # exception bytes +16: bb 01 3c 03
def find_line(lines, prefix, log):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # protected suite has unproven line-dependent loop-jump coverage
    ...
    # CPython 3.13, first line 35; 172 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 2 (log)
    # 000004  LOAD_ATTR 1 (start + NULL|self)
    # 000024  CALL 0
    # 000032  POP_TOP
    # 000034  NOP
    # 000036  LOAD_FAST 0 (lines)
    # 000038  GET_ITER
    # 000040  FOR_ITER 29 (to 102)
    # 000044  STORE_FAST 3 (line)
    # 000046  LOAD_FAST 3 (line)
    # 000048  LOAD_ATTR 3 (startswith + NULL|self)
    # 000068  LOAD_FAST 1 (prefix)
    # 000070  CALL 1
    # 000078  TO_BOOL
    # 000086  POP_JUMP_IF_TRUE 2 (to 94)
    # 000090  JUMP_BACKWARD 27 (to 40)
    # 000094  LOAD_FAST 3 (line)
    # 000096  SWAP 2
    # 000098  POP_TOP
    # 000100  RETURN_VALUE
    # 000102  END_FOR
    # 000104  POP_TOP
    # 000106  RETURN_CONST 0 (None)
    # 000108  PUSH_EXC_INFO
    # 000110  LOAD_GLOBAL 4 (UnicodeError)
    # 000120  CHECK_EXC_MATCH
    # 000122  POP_JUMP_IF_FALSE 19 (to 164)
    # 000126  POP_TOP
    # 000128  LOAD_FAST 2 (log)
    # 000130  LOAD_ATTR 7 (error + NULL|self)
    # 000150  CALL 0
    # 000158  POP_TOP
    # 000160  POP_EXCEPT
    # 000162  RETURN_CONST 0 (None)
    # 000164  RERAISE 0
    # 000166  COPY 3
    # 000168  POP_EXCEPT
    # 000170  RERAISE 1
    # exception table: 23 encoded bytes (validated)
    # exception bytes +0: 92 19 36 00 af 03 36 00 b3 02 36 00 b6 1a 41 13
    # exception bytes +16: 03 c1 12 01 41 13 03
