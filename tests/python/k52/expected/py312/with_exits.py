# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Context-manager suites that end in a try or always return a value.'
def save_text(log, stream, text):
    with stream:
        try:
            stream.write(text)
        except OSError as error:
            log.error('cannot write %s', error)
    log.debug('saved')
def count_up(registry, key):
    with registry.mutex:
        try:
            registry.counts[key] += 1
        except KeyError as missing:
            registry.restore(missing)
def write_quietly(stream, text):
    with stream:
        try:
            stream.write(text)
        except OSError:
            pass
def close_all(guard, items):
    with guard:
        for item in items:
            item.close()
        try:
            guard.commit()
        except RuntimeError:
            guard.rollback()
def reraise_all(guard, waiter, made):
    with guard:
        try:
            waiter.wait()
        except (SystemExit, KeyboardInterrupt):
            raise
        except BaseException:
            made.close()
            raise
    return made
def read_or_false(path):
    with open(path) as stream:
        return stream.read()
    return False
def listing(root, quiet):
    with quiet(Exception):
        return root.names()
    with quiet(Exception):
        return root.packed_names()
    return []
def stamp(root, quiet, cache):
    with quiet(OSError):
        return root.stat().modified
    cache.clear()
def nested_managers(options, items):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.12, first line 73; 274 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (options)
    # 000004  LOAD_ATTR 0 (source)
    # 000024  BEFORE_WITH
    # 000026  STORE_FAST 2 (source)
    # 000028  NOP
    # 000030  LOAD_FAST 0 (options)
    # 000032  LOAD_ATTR 2 (target)
    # 000052  BEFORE_WITH
    # 000054  STORE_FAST 3 (target)
    # 000056  LOAD_FAST 1 (items)
    # 000058  GET_ITER
    # 000060  FOR_ITER 34 (to 132)
    # 000064  STORE_FAST 4 (item)
    # 000066  LOAD_FAST 3 (target)
    # 000068  LOAD_ATTR 5 (NULL|self + write)
    # 000088  LOAD_FAST 2 (source)
    # 000090  LOAD_ATTR 7 (NULL|self + convert)
    # 000110  LOAD_FAST 4 (item)
    # 000112  CALL 1
    # 000120  CALL 1
    # 000128  POP_TOP
    # 000130  JUMP_BACKWARD 36 (to 60)
    # 000132  END_FOR
    # 000134  NOP
    # 000136  LOAD_CONST 0 (None)
    # 000138  LOAD_CONST 0 (None)
    # 000140  LOAD_CONST 0 (None)
    # 000142  CALL 2
    # 000150  POP_TOP
    # 000152  LOAD_CONST 0 (None)
    # 000154  LOAD_CONST 0 (None)
    # 000156  LOAD_CONST 0 (None)
    # 000158  CALL 2
    # 000166  POP_TOP
    # 000168  RETURN_CONST 0 (None)
    # 000170  PUSH_EXC_INFO
    # 000172  WITH_EXCEPT_START
    # 000174  POP_JUMP_IF_TRUE 1 (to 178)
    # 000176  RERAISE 2
    # 000178  POP_TOP
    # 000180  POP_EXCEPT
    # 000182  POP_TOP
    # 000184  POP_TOP
    # 000186  JUMP_BACKWARD 18 (to 152)
    # 000188  COPY 3
    # 000190  POP_EXCEPT
    # 000192  RERAISE 1
    # 000194  PUSH_EXC_INFO
    # 000196  LOAD_GLOBAL 8 (ValueError)
    # 000206  CHECK_EXC_MATCH
    # 000208  POP_JUMP_IF_FALSE 16 (to 242)
    # 000210  STORE_FAST 5 (error)
    # 000212  LOAD_GLOBAL 11 (NULL + SystemExit)
    # 000222  LOAD_FAST 5 (error)
    # 000224  CALL 1
    # 000232  RAISE_VARARGS 1
    # 000234  LOAD_CONST 0 (None)
    # 000236  STORE_FAST 5 (error)
    # 000238  DELETE_FAST 5 (error)
    # 000240  RERAISE 1
    # 000242  RERAISE 0
    # 000244  COPY 3
    # 000246  POP_EXCEPT
    # 000248  RERAISE 1
    # 000250  PUSH_EXC_INFO
    # 000252  WITH_EXCEPT_START
    # 000254  POP_JUMP_IF_TRUE 1 (to 258)
    # 000256  RERAISE 2
    # 000258  POP_TOP
    # 000260  POP_EXCEPT
    # 000262  POP_TOP
    # 000264  POP_TOP
    # 000266  RETURN_CONST 0 (None)
    # 000268  COPY 3
    # 000270  POP_EXCEPT
    # 000272  RERAISE 1
    # exception table: 63 encoded bytes (validated)
    # exception bytes +0: 8d 01 41 3d 03 8f 0c 41 21 02 9b 28 41 15 05 c1
    # exception bytes +16: 04 08 41 21 02 c1 15 05 41 1e 09 c1 1a 07 41 21
    # exception bytes +32: 02 c1 21 09 41 3a 05 c1 2a 0b 41 35 05 c1 35 05
    # exception bytes +48: 41 3a 05 c1 3a 03 41 3d 03 c1 3d 05 42 06 07
