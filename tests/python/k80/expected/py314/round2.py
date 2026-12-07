# INCOMPLETE Python module; marked fallback bodies are not recovered source
def else_nested_try(worker, log):
    'Stop, then join.'
    try:
        worker.stop()
    except OSError:
        pass
    else:
        try:
            worker.join()
        except OSError:
            pass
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
def locked_bare_return(self, emit):
    'Emit once.'
    # FALLBACK code object 4; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 46; 204 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (self)
    # 000004  LOAD_ATTR 0 (lock)
    # 000024  COPY 1
    # 000026  LOAD_SPECIAL 1 (__exit__)
    # 000028  SWAP 2
    # 000030  SWAP 3
    # 000032  LOAD_SPECIAL 0 (__enter__)
    # 000034  CALL 0
    # 000042  POP_TOP
    # 000044  LOAD_FAST_BORROW 0 (self)
    # 000046  LOAD_ATTR 2 (handle)
    # 000066  POP_JUMP_IF_NOT_NONE 12 (to 94)
    # 000070  NOT_TAKEN
    # 000072  NOP
    # 000074  LOAD_CONST 1 (None)
    # 000076  LOAD_CONST 1 (None)
    # 000078  LOAD_CONST 1 (None)
    # 000080  CALL 3
    # 000088  POP_TOP
    # 000090  LOAD_CONST 1 (None)
    # 000092  RETURN_VALUE
    # 000094  LOAD_FAST_BORROW 1 (emit)
    # 000096  PUSH_NULL
    # 000098  LOAD_FAST_BORROW 0 (self)
    # 000100  LOAD_ATTR 2 (handle)
    # 000120  CALL 1
    # 000128  POP_TOP
    # 000130  LOAD_CONST 1 (None)
    # 000132  LOAD_FAST_BORROW 0 (self)
    # 000134  STORE_ATTR 1 (handle)
    # 000144  LOAD_CONST 1 (None)
    # 000146  LOAD_CONST 1 (None)
    # 000148  LOAD_CONST 1 (None)
    # 000150  CALL 3
    # 000158  POP_TOP
    # 000160  LOAD_CONST 1 (None)
    # 000162  RETURN_VALUE
    # 000164  PUSH_EXC_INFO
    # 000166  WITH_EXCEPT_START
    # 000168  TO_BOOL
    # 000176  POP_JUMP_IF_TRUE 2 (to 184)
    # 000180  NOT_TAKEN
    # 000182  RERAISE 2
    # 000184  POP_TOP
    # 000186  POP_EXCEPT
    # 000188  POP_TOP
    # 000190  POP_TOP
    # 000192  POP_TOP
    # 000194  LOAD_CONST 1 (None)
    # 000196  RETURN_VALUE
    # 000198  COPY 3
    # 000200  POP_EXCEPT
    # 000202  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 95 10 41 12 05 af 19 41 12 05 c1 12 0b 41 23 09
def guarded_insert(self, data, sink):
    if self.ready:
        if not self.paused:
            try:
                head = data[0:data.index(' ')]
            except ValueError:
                head = ''
            sink.append((head, data))
            return None
        return None
