# INCOMPLETE Python module; marked fallback bodies are not recovered source
def else_nested_try(worker, log):
    'Stop, then join.'
    try:
        worker.stop()
    except OSError:
        return None
    try:
        worker.join()
    except OSError:
        pass
    return None
def handler_then_branch(table, key, item):
    'Drop a mapped slot.'
    try:
        slot = table[item]
    except KeyError:
        return None
    if slot:
        try:
            del table[slot]
        except KeyError:
            pass
        return None
    return None
def guarded_release(self):
    try:
        done = self.done
    except AttributeError:
        return None
    if done:
        return None
    if self.quiet:
        self.release()
        return None
    try:
        self.release()
    except:
        pass
    return None
def locked_bare_return(self, emit):
    'Emit once.'
    with self.lock:
        if self.handle is None:
            return None
        emit(self.handle)
        self.handle = None
def guarded_insert(self, data, sink):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 55; 84 code bytes
    # 000000  LOAD_FAST 0 (self)
    # 000002  LOAD_ATTR 0 (ready)
    # 000004  POP_JUMP_IF_FALSE 38 (to 76)
    # 000006  LOAD_FAST 0 (self)
    # 000008  LOAD_ATTR 1 (paused)
    # 000010  POP_JUMP_IF_TRUE 40 (to 80)
    # 000012  SETUP_FINALLY 11 (to 36)
    # 000014  LOAD_FAST 1 (data)
    # 000016  LOAD_CONST 1 (0)
    # 000018  LOAD_FAST 1 (data)
    # 000020  LOAD_METHOD 2 (index)
    # 000022  LOAD_CONST 2 ( )
    # 000024  CALL_METHOD 1
    # 000026  BUILD_SLICE 2
    # 000028  BINARY_SUBSCR
    # 000030  STORE_FAST 3 (head)
    # 000032  POP_BLOCK
    # 000034  JUMP_FORWARD 11 (to 58)
    # 000036  DUP_TOP
    # 000038  LOAD_GLOBAL 3 (ValueError)
    # 000040  JUMP_IF_NOT_EXC_MATCH 28 (to 56)
    # 000042  POP_TOP
    # 000044  POP_TOP
    # 000046  POP_TOP
    # 000048  LOAD_CONST 3
    # 000050  STORE_FAST 3 (head)
    # 000052  POP_EXCEPT
    # 000054  JUMP_FORWARD 1 (to 58)
    # 000056  RERAISE 0
    # 000058  LOAD_FAST 2 (sink)
    # 000060  LOAD_METHOD 4 (append)
    # 000062  LOAD_FAST 3 (head)
    # 000064  LOAD_FAST 1 (data)
    # 000066  BUILD_TUPLE 2
    # 000068  CALL_METHOD 1
    # 000070  POP_TOP
    # 000072  LOAD_CONST 0 (None)
    # 000074  RETURN_VALUE
    # 000076  LOAD_CONST 0 (None)
    # 000078  RETURN_VALUE
    # 000080  LOAD_CONST 0 (None)
    # 000082  RETURN_VALUE
