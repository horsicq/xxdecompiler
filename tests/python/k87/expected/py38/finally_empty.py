# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K87 fixture: a try statement whose final suite is `pass` inside another\x0atry statement (compile only).'
def run_guarded(task, log):
    try:
        try:
            try:
                task.run()
            except:
                log.append(1)
        finally:
            pass
    finally:
        log.append(3)
def run_logged(task, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 19; 90 code bytes
    # 000000  SETUP_FINALLY 56 (to 58) | 000002  SETUP_FINALLY 48 (to 52) | 000004  SETUP_FINALLY 12 (to 18) | 000006  LOAD_FAST 0 (task) | 000008  LOAD_METHOD 1 (run) | 000010  CALL_METHOD 0 | 000012  POP_TOP | 000014  POP_BLOCK | 000016  JUMP_FORWARD 30 (to 48) | 000018  DUP_TOP | 000020  LOAD_GLOBAL 2 (ValueError) | 000022  COMPARE_OP 10 (exception match) | 000024  POP_JUMP_IF_FALSE 46 (to 46) | 000026  POP_TOP | 000028  POP_TOP | 000030  POP_TOP | 000032  LOAD_FAST 1 (log) | 000034  LOAD_METHOD 3 (append) | 000036  LOAD_CONST 1 (1) | 000038  CALL_METHOD 1 | 000040  POP_TOP | 000042  POP_EXCEPT | 000044  JUMP_FORWARD 2 (to 48) | 000046  END_FINALLY | 000048  POP_BLOCK | 000050  BEGIN_FINALLY | 000052  END_FINALLY | 000054  POP_BLOCK | 000056  BEGIN_FINALLY | 000058  SETUP_FINALLY 12 (to 72) | 000060  LOAD_FAST 1 (log) | 000062  LOAD_METHOD 0 (pop) | 000064  CALL_METHOD 0 | 000066  POP_TOP | 000068  POP_BLOCK | 000070  JUMP_FORWARD 12 (to 84) | 000072  POP_TOP | 000074  POP_TOP | 000076  POP_TOP | 000078  POP_EXCEPT | 000080  JUMP_FORWARD 2 (to 84) | 000082  END_FINALLY | 000084  END_FINALLY | 000086  LOAD_CONST 0 (None) | 000088  RETURN_VALUE | 
