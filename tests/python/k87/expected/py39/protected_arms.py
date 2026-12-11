# INCOMPLETE Python module; marked fallback bodies are not recovered source
def descriptor(handle):
    if handle.ready:
        try:
            return handle.number()
        except ValueError:
            return -1
    else:
        return -1
def store(table, path, save):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 18; 62 code bytes
    # 000000  LOAD_FAST 0 (table) | 000002  LOAD_ATTR 0 (stale) | 000004  POP_JUMP_IF_FALSE 54 (to 54) | 000006  LOAD_FAST 0 (table) | 000008  LOAD_METHOD 1 (rebuild) | 000010  CALL_METHOD 0 | 000012  POP_TOP | 000014  LOAD_FAST 2 (save) | 000016  POP_JUMP_IF_FALSE 58 (to 58) | 000018  SETUP_FINALLY 14 (to 34) | 000020  LOAD_FAST 0 (table) | 000022  LOAD_METHOD 2 (dump) | 000024  LOAD_FAST 1 (path) | 000026  CALL_METHOD 1 | 000028  POP_TOP | 000030  POP_BLOCK | 000032  JUMP_ABSOLUTE 58 (to 58) | 000034  DUP_TOP | 000036  LOAD_GLOBAL 3 (OSError) | 000038  JUMP_IF_NOT_EXC_MATCH 50 (to 50) | 000040  POP_TOP | 000042  POP_TOP | 000044  POP_TOP | 000046  POP_EXCEPT | 000048  JUMP_ABSOLUTE 58 (to 58) | 000050  RERAISE | 000052  JUMP_FORWARD 4 (to 58) | 000054  LOAD_CONST 0 (None) | 000056  STORE_FAST 0 (table) | 000058  LOAD_FAST 0 (table) | 000060  RETURN_VALUE | 
def save_tables(table, path, save, report):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 31; 94 code bytes
    # 000000  LOAD_FAST 0 (table) | 000002  LOAD_ATTR 0 (stale) | 000004  POP_JUMP_IF_FALSE 82 (to 82) | 000006  LOAD_FAST 0 (table) | 000008  LOAD_METHOD 1 (rebuild) | 000010  CALL_METHOD 0 | 000012  POP_TOP | 000014  LOAD_FAST 2 (save) | 000016  POP_JUMP_IF_FALSE 90 (to 90) | 000018  SETUP_FINALLY 14 (to 34) | 000020  LOAD_FAST 0 (table) | 000022  LOAD_METHOD 2 (dump) | 000024  LOAD_FAST 1 (path) | 000026  CALL_METHOD 1 | 000028  POP_TOP | 000030  POP_BLOCK | 000032  JUMP_ABSOLUTE 90 (to 90) | 000034  DUP_TOP | 000036  LOAD_GLOBAL 3 (OSError) | 000038  JUMP_IF_NOT_EXC_MATCH 78 (to 78) | 000040  POP_TOP | 000042  STORE_FAST 4 (exc) | 000044  POP_TOP | 000046  SETUP_FINALLY 22 (to 70) | 000048  LOAD_FAST 3 (report) | 000050  LOAD_CONST 1 (cannot write %s) | 000052  LOAD_FAST 4 (exc) | 000054  CALL_FUNCTION 2 | 000056  POP_TOP | 000058  POP_BLOCK | 000060  POP_EXCEPT | 000062  LOAD_CONST 0 (None) | 000064  STORE_FAST 4 (exc) | 000066  DELETE_FAST 4 (exc) | 000068  JUMP_ABSOLUTE 90 (to 90) | 000070  LOAD_CONST 0 (None) | 000072  STORE_FAST 4 (exc) | 000074  DELETE_FAST 4 (exc) | 000076  RERAISE | 000078  RERAISE | 000080  JUMP_FORWARD 8 (to 90) | 000082  LOAD_FAST 0 (table) | 000084  LOAD_METHOD 4 (cached) | 000086  CALL_METHOD 0 | 000088  STORE_FAST 0 (table) | 000090  LOAD_FAST 0 (table) | 000092  RETURN_VALUE | 
def archive(target, objects, tool):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 44; 96 code bytes
    # 000000  LOAD_FAST 0 (target) | 000002  LOAD_METHOD 0 (outdated) | 000004  LOAD_FAST 1 (objects) | 000006  CALL_METHOD 1 | 000008  POP_JUMP_IF_FALSE 84 (to 84) | 000010  LOAD_FAST 0 (target) | 000012  LOAD_METHOD 1 (prepare) | 000014  CALL_METHOD 0 | 000016  POP_TOP | 000018  LOAD_FAST 2 (tool) | 000020  POP_JUMP_IF_FALSE 92 (to 92) | 000022  SETUP_FINALLY 14 (to 38) | 000024  LOAD_FAST 0 (target) | 000026  LOAD_METHOD 2 (run) | 000028  LOAD_FAST 2 (tool) | 000030  CALL_METHOD 1 | 000032  POP_TOP | 000034  POP_BLOCK | 000036  JUMP_ABSOLUTE 92 (to 92) | 000038  DUP_TOP | 000040  LOAD_GLOBAL 3 (RuntimeError) | 000042  JUMP_IF_NOT_EXC_MATCH 80 (to 80) | 000044  POP_TOP | 000046  STORE_FAST 3 (exc) | 000048  POP_TOP | 000050  SETUP_FINALLY 20 (to 72) | 000052  LOAD_GLOBAL 4 (ValueError) | 000054  LOAD_FAST 3 (exc) | 000056  CALL_FUNCTION 1 | 000058  RAISE_VARARGS 1 | 000060  POP_BLOCK | 000062  POP_EXCEPT | 000064  LOAD_CONST 0 (None) | 000066  STORE_FAST 3 (exc) | 000068  DELETE_FAST 3 (exc) | 000070  JUMP_ABSOLUTE 92 (to 92) | 000072  LOAD_CONST 0 (None) | 000074  STORE_FAST 3 (exc) | 000076  DELETE_FAST 3 (exc) | 000078  RERAISE | 000080  RERAISE | 000082  JUMP_FORWARD 8 (to 92) | 000084  LOAD_FAST 0 (target) | 000086  LOAD_METHOD 5 (skip) | 000088  CALL_METHOD 0 | 000090  POP_TOP | 000092  LOAD_CONST 0 (None) | 000094  RETURN_VALUE | 
