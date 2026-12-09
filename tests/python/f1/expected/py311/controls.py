# INCOMPLETE Python module; marked fallback bodies are not recovered source
def whichmodule(obj, name, modules, get):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 7; 134 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 2 (modules)
    # 000004  GET_ITER
    # 000006  FOR_ITER 61 (to 130)
    # 000008  UNPACK_SEQUENCE 2
    # 000012  STORE_FAST 4 (module_name)
    # 000014  STORE_FAST 5 (module)
    # 000016  LOAD_FAST 4 (module_name)
    # 000018  LOAD_CONST 1 (__main__)
    # 000020  COMPARE_OP 2 (==)
    # 000026  POP_JUMP_FORWARD_IF_TRUE 8 (to 44)
    # 000028  LOAD_FAST 4 (module_name)
    # 000030  LOAD_CONST 2 (__mp_main__)
    # 000032  COMPARE_OP 2 (==)
    # 000038  POP_JUMP_FORWARD_IF_TRUE 2 (to 44)
    # 000040  LOAD_FAST 5 (module)
    # 000042  POP_JUMP_FORWARD_IF_NOT_NONE 1 (to 46)
    # 000044  JUMP_BACKWARD 20 (to 6)
    # 000046  NOP
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST 3 (get)
    # 000052  LOAD_FAST 5 (module)
    # 000054  LOAD_FAST 1 (name)
    # 000056  PRECALL 2
    # 000060  CALL 2
    # 000070  LOAD_CONST 3 (0)
    # 000072  BINARY_SUBSCR
    # 000082  LOAD_FAST 0 (obj)
    # 000084  IS_OP 0
    # 000086  POP_JUMP_FORWARD_IF_FALSE 4 (to 96)
    # 000088  LOAD_FAST 4 (module_name)
    # 000090  SWAP 2
    # 000092  POP_TOP
    # 000094  RETURN_VALUE
    # 000096  JUMP_BACKWARD 46 (to 6)
    # 000098  PUSH_EXC_INFO
    # 000100  LOAD_GLOBAL 0 (AttributeError)
    # 000112  CHECK_EXC_MATCH
    # 000114  POP_JUMP_FORWARD_IF_FALSE 3 (to 122)
    # 000116  POP_TOP
    # 000118  POP_EXCEPT
    # 000120  JUMP_BACKWARD 58 (to 6)
    # 000122  RERAISE 0
    # 000124  COPY 3
    # 000126  POP_EXCEPT
    # 000128  RERAISE 1
    # 000130  LOAD_CONST 1 (__main__)
    # 000132  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 98 15 31 02 b1 0a 3e 05 bd 01 3e 05
def try_if(jobs, run, log):
    for job in jobs:
        try:
            if run(job):
                log(job)
            continue
        except AttributeError:
            continue
def try_if_else(jobs, run, log):
    for job in jobs:
        try:
            if run(job):
                log(job)
            else:
                run(log)
        except AttributeError:
            continue
def else_if(jobs, run, log):
    for job in jobs:
        try:
            held = run(job)
        except Exception as error:
            raise TypeError(job) from error
        else:
            if not held:
                log(job)
    return jobs
def else_if_pass(jobs, run, log):
    for job in jobs:
        try:
            held = run(job)
        except Exception:
            continue
        else:
            if not held:
                log(job)
    return jobs
def genexpr_filter(jobs, run, log):
    return run(job for job in jobs if job and log)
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
        if not m or not callable(getattr(self, getter)):
            continue
        self.data[m.group('name')] = None
    return None
