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
    # CPython 3.13, first line 73; 298 code bytes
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
    # 000060  FOR_ITER 35 (to 134)
    # 000064  STORE_FAST 4 (item)
    # 000066  LOAD_FAST 3 (target)
    # 000068  LOAD_ATTR 5 (write + NULL|self)
    # 000088  LOAD_FAST 2 (source)
    # 000090  LOAD_ATTR 7 (convert + NULL|self)
    # 000110  LOAD_FAST 4 (item)
    # 000112  CALL 1
    # 000120  CALL 1
    # 000128  POP_TOP
    # 000130  JUMP_BACKWARD 37 (to 60)
    # 000134  END_FOR
    # 000136  POP_TOP
    # 000138  LOAD_CONST 0 (None)
    # 000140  LOAD_CONST 0 (None)
    # 000142  LOAD_CONST 0 (None)
    # 000144  CALL 2
    # 000152  POP_TOP
    # 000154  LOAD_CONST 0 (None)
    # 000156  LOAD_CONST 0 (None)
    # 000158  LOAD_CONST 0 (None)
    # 000160  CALL 2
    # 000168  POP_TOP
    # 000170  RETURN_CONST 0 (None)
    # 000172  PUSH_EXC_INFO
    # 000174  WITH_EXCEPT_START
    # 000176  TO_BOOL
    # 000184  POP_JUMP_IF_TRUE 1 (to 190)
    # 000188  RERAISE 2
    # 000190  POP_TOP
    # 000192  POP_EXCEPT
    # 000194  POP_TOP
    # 000196  POP_TOP
    # 000198  JUMP_BACKWARD_NO_INTERRUPT 23 (to 154)
    # 000200  COPY 3
    # 000202  POP_EXCEPT
    # 000204  RERAISE 1
    # 000206  PUSH_EXC_INFO
    # 000208  LOAD_GLOBAL 8 (ValueError)
    # 000218  CHECK_EXC_MATCH
    # 000220  POP_JUMP_IF_FALSE 16 (to 256)
    # 000224  STORE_FAST 5 (error)
    # 000226  LOAD_GLOBAL 11 (SystemExit + NULL)
    # 000236  LOAD_FAST 5 (error)
    # 000238  CALL 1
    # 000246  RAISE_VARARGS 1
    # 000248  LOAD_CONST 0 (None)
    # 000250  STORE_FAST 5 (error)
    # 000252  DELETE_FAST 5 (error)
    # 000254  RERAISE 1
    # 000256  RERAISE 0
    # 000258  COPY 3
    # 000260  POP_EXCEPT
    # 000262  RERAISE 1
    # 000264  PUSH_EXC_INFO
    # 000266  WITH_EXCEPT_START
    # 000268  TO_BOOL
    # 000276  POP_JUMP_IF_TRUE 1 (to 282)
    # 000280  RERAISE 2
    # 000282  POP_TOP
    # 000284  POP_EXCEPT
    # 000286  POP_TOP
    # 000288  POP_TOP
    # 000290  RETURN_CONST 0 (None)
    # 000292  COPY 3
    # 000294  POP_EXCEPT
    # 000296  RERAISE 1
    # exception table: 75 encoded bytes (validated)
    # exception bytes +0: 8d 01 42 04 03 8f 0c 41 27 02 9b 2a 41 16 05 c1
    # exception bytes +16: 05 08 41 27 02 c1 16 0a 41 24 09 c1 20 03 41 27
    # exception bytes +32: 02 c1 23 01 42 04 03 c1 24 03 41 27 02 c1 27 0a
    # exception bytes +48: 42 01 05 c1 31 0b 41 3c 05 c1 3c 05 42 01 05 c2
    # exception bytes +64: 01 03 42 04 03 c2 04 0a 42 12 07
