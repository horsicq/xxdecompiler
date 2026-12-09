# INCOMPLETE Python module; marked fallback bodies are not recovered source
def whichmodule(obj, name, modules, get):
    for (module_name, module) in modules:
        if module_name == '__main__' or (module_name == '__mp_main__' or module is None):
            continue
        try:
            if get(module, name)[0] is obj:
                return module_name
        except AttributeError:
            continue
    return '__main__'
def try_if(jobs, run, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 21; 104 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 27 (to 64)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 3 (job)
    # 000020  CALL 1
    # 000028  TO_BOOL
    # 000036  POP_JUMP_IF_FALSE 10 (to 60)
    # 000040  LOAD_FAST 2 (log)
    # 000042  PUSH_NULL
    # 000044  LOAD_FAST 3 (job)
    # 000046  CALL 1
    # 000054  POP_TOP
    # 000056  JUMP_BACKWARD 27 (to 6)
    # 000060  JUMP_BACKWARD 29 (to 6)
    # 000064  END_FOR
    # 000066  POP_TOP
    # 000068  RETURN_CONST 0 (None)
    # 000070  PUSH_EXC_INFO
    # 000072  LOAD_GLOBAL 0 (AttributeError)
    # 000082  CHECK_EXC_MATCH
    # 000084  POP_JUMP_IF_FALSE 4 (to 96)
    # 000088  POP_TOP
    # 000090  POP_EXCEPT
    # 000092  JUMP_BACKWARD 45 (to 6)
    # 000096  RERAISE 0
    # 000098  COPY 3
    # 000100  POP_EXCEPT
    # 000102  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 15 23 02 a3 0a 31 05 b0 01 31 05
def try_if_else(jobs, run, log):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # protected suite has unproven line-dependent loop-jump coverage
    ...
    # CPython 3.13, first line 30; 120 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 35 (to 80)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 3 (job)
    # 000020  CALL 1
    # 000028  TO_BOOL
    # 000036  POP_JUMP_IF_FALSE 10 (to 60)
    # 000040  LOAD_FAST 2 (log)
    # 000042  PUSH_NULL
    # 000044  LOAD_FAST 3 (job)
    # 000046  CALL 1
    # 000054  POP_TOP
    # 000056  JUMP_BACKWARD 27 (to 6)
    # 000060  LOAD_FAST 1 (run)
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST 2 (log)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  JUMP_BACKWARD 37 (to 6)
    # 000080  END_FOR
    # 000082  POP_TOP
    # 000084  RETURN_CONST 0 (None)
    # 000086  PUSH_EXC_INFO
    # 000088  LOAD_GLOBAL 0 (AttributeError)
    # 000098  CHECK_EXC_MATCH
    # 000100  POP_JUMP_IF_FALSE 4 (to 112)
    # 000104  POP_TOP
    # 000106  POP_EXCEPT
    # 000108  JUMP_BACKWARD 53 (to 6)
    # 000112  RERAISE 0
    # 000114  COPY 3
    # 000116  POP_EXCEPT
    # 000118  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 87 15 2b 02 9e 08 2b 02 ab 0a 39 05 b8 01 39 05
def else_if(jobs, run, log):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # protected loop tail keeps an unproven clause-end latch
    ...
    # CPython 3.13, first line 41; 136 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 29 (to 68)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 3 (job)
    # 000020  CALL 1
    # 000028  STORE_FAST 4 (held)
    # 000030  LOAD_FAST 4 (held)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_TRUE 10 (to 64)
    # 000044  LOAD_FAST 2 (log)
    # 000046  PUSH_NULL
    # 000048  LOAD_FAST 3 (job)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  JUMP_BACKWARD 29 (to 6)
    # 000064  JUMP_BACKWARD 31 (to 6)
    # 000068  END_FOR
    # 000070  POP_TOP
    # 000072  LOAD_FAST 0 (jobs)
    # 000074  RETURN_VALUE
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 0 (Exception)
    # 000088  CHECK_EXC_MATCH
    # 000090  POP_JUMP_IF_FALSE 17 (to 128)
    # 000094  STORE_FAST 5 (error)
    # 000096  LOAD_GLOBAL 3 (TypeError + NULL)
    # 000106  LOAD_FAST 3 (job)
    # 000108  CALL 1
    # 000116  LOAD_FAST 5 (error)
    # 000118  RAISE_VARARGS 2
    # 000120  LOAD_CONST 0 (None)
    # 000122  STORE_FAST 5 (error)
    # 000124  DELETE_FAST 5 (error)
    # 000126  RERAISE 1
    # 000128  RERAISE 0
    # 000130  COPY 3
    # 000132  POP_EXCEPT
    # 000134  RERAISE 1
    # exception table: 18 encoded bytes (validated)
    # exception bytes +0: 87 08 26 02 a6 0a 41 01 05 b0 0c 3c 05 bc 05 41
    # exception bytes +16: 01 05
def else_if_pass(jobs, run, log):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # protected loop tail keeps an unproven clause-end latch
    ...
    # CPython 3.13, first line 53; 110 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 29 (to 68)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 3 (job)
    # 000020  CALL 1
    # 000028  STORE_FAST 4 (held)
    # 000030  LOAD_FAST 4 (held)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_TRUE 10 (to 64)
    # 000044  LOAD_FAST 2 (log)
    # 000046  PUSH_NULL
    # 000048  LOAD_FAST 3 (job)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  JUMP_BACKWARD 29 (to 6)
    # 000064  JUMP_BACKWARD 31 (to 6)
    # 000068  END_FOR
    # 000070  POP_TOP
    # 000072  LOAD_FAST 0 (jobs)
    # 000074  RETURN_VALUE
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 0 (Exception)
    # 000088  CHECK_EXC_MATCH
    # 000090  POP_JUMP_IF_FALSE 4 (to 102)
    # 000094  POP_TOP
    # 000096  POP_EXCEPT
    # 000098  JUMP_BACKWARD 48 (to 6)
    # 000102  RERAISE 0
    # 000104  COPY 3
    # 000106  POP_EXCEPT
    # 000108  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 26 02 a6 0a 34 05 b3 01 34 05
def genexpr_filter(jobs, run, log):
    return run(job for job in jobs if job if log)
def listcomp_filter(jobs, run, log):
    return [job for job in jobs if job if log(job)]
def listcomp_in_loop(jobs, run, log):
    for job in jobs:
        held = [part for part in job if part if log(part)]
        run(held)
    return None
def getter_loop(self, names):
    for getter in names:
        m = self.match(getter)
        if not (m and callable(getattr(self, getter))):
            continue
        self.data[m.group('name')] = None
    return None
