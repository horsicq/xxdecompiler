# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K97 fixture: `return value` from a for loop that runs inside a try statement.'
def first_match(items, wanted):
    try:
        for item in items:
            if item.name == wanted:
                return item
    except AttributeError:
        pass
def first_ready(jobs):
    try:
        for job in jobs:
            if job.ready():
                return job
    finally:
        jobs.close()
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
    log.start()
    try:
        for line in lines:
            if line.startswith(prefix):
                return line
    except UnicodeError:
        log.error()
