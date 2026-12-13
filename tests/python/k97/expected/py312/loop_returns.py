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
    log.start()
    try:
        for line in lines:
            if line.startswith(prefix):
                return line
    except UnicodeError:
        log.error()
