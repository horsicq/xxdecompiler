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
    if table.stale:
        table.rebuild()
        if save:
            try:
                table.dump(path)
            except OSError:
                pass
    else:
        table = None
    return table
def save_tables(table, path, save, report):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # legacy try normal exit is not JUMP_FORWARD
    ...
    # CPython 3.8, first line 31; 92 code bytes
    # 000000  LOAD_FAST 0 (table) | 000002  LOAD_ATTR 0 (stale) | 000004  POP_JUMP_IF_FALSE 80 (to 80) | 000006  LOAD_FAST 0 (table) | 000008  LOAD_METHOD 1 (rebuild) | 000010  CALL_METHOD 0 | 000012  POP_TOP | 000014  LOAD_FAST 2 (save) | 000016  POP_JUMP_IF_FALSE 88 (to 88) | 000018  SETUP_FINALLY 14 (to 34) | 000020  LOAD_FAST 0 (table) | 000022  LOAD_METHOD 2 (dump) | 000024  LOAD_FAST 1 (path) | 000026  CALL_METHOD 1 | 000028  POP_TOP | 000030  POP_BLOCK | 000032  JUMP_ABSOLUTE 88 (to 88) | 000034  DUP_TOP | 000036  LOAD_GLOBAL 3 (OSError) | 000038  COMPARE_OP 10 (exception match) | 000040  POP_JUMP_IF_FALSE 76 (to 76) | 000042  POP_TOP | 000044  STORE_FAST 4 (exc) | 000046  POP_TOP | 000048  SETUP_FINALLY 14 (to 64) | 000050  LOAD_FAST 3 (report) | 000052  LOAD_CONST 1 (cannot write %s) | 000054  LOAD_FAST 4 (exc) | 000056  CALL_FUNCTION 2 | 000058  POP_TOP | 000060  POP_BLOCK | 000062  BEGIN_FINALLY | 000064  LOAD_CONST 0 (None) | 000066  STORE_FAST 4 (exc) | 000068  DELETE_FAST 4 (exc) | 000070  END_FINALLY | 000072  POP_EXCEPT | 000074  JUMP_ABSOLUTE 88 (to 88) | 000076  END_FINALLY | 000078  JUMP_FORWARD 8 (to 88) | 000080  LOAD_FAST 0 (table) | 000082  LOAD_METHOD 4 (cached) | 000084  CALL_METHOD 0 | 000086  STORE_FAST 0 (table) | 000088  LOAD_FAST 0 (table) | 000090  RETURN_VALUE | 
def archive(target, objects, tool):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # legacy try normal exit is not JUMP_FORWARD
    ...
    # CPython 3.8, first line 44; 94 code bytes
    # 000000  LOAD_FAST 0 (target) | 000002  LOAD_METHOD 0 (outdated) | 000004  LOAD_FAST 1 (objects) | 000006  CALL_METHOD 1 | 000008  POP_JUMP_IF_FALSE 82 (to 82) | 000010  LOAD_FAST 0 (target) | 000012  LOAD_METHOD 1 (prepare) | 000014  CALL_METHOD 0 | 000016  POP_TOP | 000018  LOAD_FAST 2 (tool) | 000020  POP_JUMP_IF_FALSE 90 (to 90) | 000022  SETUP_FINALLY 14 (to 38) | 000024  LOAD_FAST 0 (target) | 000026  LOAD_METHOD 2 (run) | 000028  LOAD_FAST 2 (tool) | 000030  CALL_METHOD 1 | 000032  POP_TOP | 000034  POP_BLOCK | 000036  JUMP_ABSOLUTE 90 (to 90) | 000038  DUP_TOP | 000040  LOAD_GLOBAL 3 (RuntimeError) | 000042  COMPARE_OP 10 (exception match) | 000044  POP_JUMP_IF_FALSE 78 (to 78) | 000046  POP_TOP | 000048  STORE_FAST 3 (exc) | 000050  POP_TOP | 000052  SETUP_FINALLY 12 (to 66) | 000054  LOAD_GLOBAL 4 (ValueError) | 000056  LOAD_FAST 3 (exc) | 000058  CALL_FUNCTION 1 | 000060  RAISE_VARARGS 1 | 000062  POP_BLOCK | 000064  BEGIN_FINALLY | 000066  LOAD_CONST 0 (None) | 000068  STORE_FAST 3 (exc) | 000070  DELETE_FAST 3 (exc) | 000072  END_FINALLY | 000074  POP_EXCEPT | 000076  JUMP_ABSOLUTE 90 (to 90) | 000078  END_FINALLY | 000080  JUMP_FORWARD 8 (to 90) | 000082  LOAD_FAST 0 (target) | 000084  LOAD_METHOD 5 (skip) | 000086  CALL_METHOD 0 | 000088  POP_TOP | 000090  LOAD_CONST 0 (None) | 000092  RETURN_VALUE | 
