# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K87 fixture: statements behind a loop that never ends (compile only).'
def serve(queue):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 6; 54 code bytes
    # 000000  SETUP_FINALLY 12 (to 14) | 000002  LOAD_FAST 0 (queue) | 000004  LOAD_METHOD 0 (pop) | 000006  CALL_METHOD 0 | 000008  POP_TOP | 000010  POP_BLOCK | 000012  JUMP_ABSOLUTE 0 (to 0) | 000014  DUP_TOP | 000016  LOAD_GLOBAL 1 (IndexError) | 000018  JUMP_IF_NOT_EXC_MATCH 38 (to 38) | 000020  POP_TOP | 000022  POP_TOP | 000024  POP_TOP | 000026  LOAD_FAST 0 (queue) | 000028  LOAD_METHOD 2 (clear) | 000030  CALL_METHOD 0 | 000032  POP_TOP | 000034  POP_EXCEPT | 000036  JUMP_ABSOLUTE 0 (to 0) | 000038  RERAISE | 000040  JUMP_ABSOLUTE 0 (to 0) | 000042  LOAD_GLOBAL 3 (print) | 000044  LOAD_CONST 1 (stopped) | 000046  CALL_FUNCTION 1 | 000048  POP_TOP | 000050  LOAD_CONST 0 (None) | 000052  RETURN_VALUE | 
def watch(lock, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 15; 60 code bytes
    # 000000  LOAD_FAST 0 (lock) | 000002  SETUP_WITH 26 (to 30) | 000004  POP_TOP | 000006  LOAD_FAST 1 (log) | 000008  LOAD_METHOD 0 (append) | 000010  LOAD_CONST 1 (1) | 000012  CALL_METHOD 1 | 000014  POP_TOP | 000016  POP_BLOCK | 000018  LOAD_CONST 0 (None) | 000020  DUP_TOP | 000022  DUP_TOP | 000024  CALL_FUNCTION 3 | 000026  POP_TOP | 000028  JUMP_ABSOLUTE 0 (to 0) | 000030  WITH_EXCEPT_START | 000032  POP_JUMP_IF_TRUE 36 (to 36) | 000034  RERAISE | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_TOP | 000042  POP_EXCEPT | 000044  POP_TOP | 000046  JUMP_ABSOLUTE 0 (to 0) | 000048  LOAD_FAST 1 (log) | 000050  LOAD_METHOD 1 (clear) | 000052  CALL_METHOD 0 | 000054  POP_TOP | 000056  LOAD_CONST 0 (None) | 000058  RETURN_VALUE | 
def drain(items, log):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 22; 36 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 14 (to 20) | 000006  STORE_FAST 2 (item) | 000008  LOAD_FAST 1 (log) | 000010  LOAD_METHOD 0 (append) | 000012  LOAD_FAST 2 (item) | 000014  CALL_METHOD 1 | 000016  POP_TOP | 000018  JUMP_ABSOLUTE 4 (to 4) | 000020  JUMP_ABSOLUTE 0 (to 0) | 000022  LOAD_FAST 1 (log) | 000024  LOAD_METHOD 0 (append) | 000026  LOAD_CONST 0 (None) | 000028  CALL_METHOD 1 | 000030  POP_TOP | 000032  LOAD_FAST 1 (log) | 000034  RETURN_VALUE | 
def classify(value, log):
    if value == 1:
        log.append('one')
    elif value == 2:
        log.append('two')
    else:
        log.append('other')
    return log
def first_line(lines, log):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 40; 36 code bytes
    # 000000  LOAD_FAST 0 (lines) | 000002  LOAD_METHOD 0 (pop) | 000004  CALL_METHOD 0 | 000006  STORE_FAST 2 (line) | 000008  LOAD_FAST 2 (line) | 000010  POP_JUMP_IF_FALSE 0 (to 0) | 000012  LOAD_FAST 1 (log) | 000014  LOAD_METHOD 1 (append) | 000016  LOAD_FAST 2 (line) | 000018  CALL_METHOD 1 | 000020  POP_TOP | 000022  JUMP_ABSOLUTE 0 (to 0) | 000024  LOAD_FAST 1 (log) | 000026  LOAD_METHOD 2 (clear) | 000028  CALL_METHOD 0 | 000030  POP_TOP | 000032  LOAD_CONST 0 (None) | 000034  RETURN_VALUE | 
