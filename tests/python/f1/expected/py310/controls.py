# INCOMPLETE Python module; marked fallback bodies are not recovered source
def whichmodule(obj, name, modules, get):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 7; 94 code bytes
    # 000000  LOAD_FAST 2 (modules)
    # 000002  GET_ITER
    # 000004  FOR_ITER 42 (to 90)
    # 000006  UNPACK_SEQUENCE 2
    # 000008  STORE_FAST 4 (module_name)
    # 000010  STORE_FAST 5 (module)
    # 000012  LOAD_FAST 4 (module_name)
    # 000014  LOAD_CONST 1 (__main__)
    # 000016  COMPARE_OP 2 (==)
    # 000018  POP_JUMP_IF_TRUE 18 (to 36)
    # 000020  LOAD_FAST 4 (module_name)
    # 000022  LOAD_CONST 2 (__mp_main__)
    # 000024  COMPARE_OP 2 (==)
    # 000026  POP_JUMP_IF_TRUE 18 (to 36)
    # 000028  LOAD_FAST 5 (module)
    # 000030  LOAD_CONST 0 (None)
    # 000032  IS_OP 0
    # 000034  POP_JUMP_IF_FALSE 19 (to 38)
    # 000036  JUMP_ABSOLUTE 2 (to 4)
    # 000038  SETUP_FINALLY 16 (to 72)
    # 000040  LOAD_FAST 3 (get)
    # 000042  LOAD_FAST 5 (module)
    # 000044  LOAD_FAST 1 (name)
    # 000046  CALL_FUNCTION 2
    # 000048  LOAD_CONST 3 (0)
    # 000050  BINARY_SUBSCR
    # 000052  LOAD_FAST 0 (obj)
    # 000054  IS_OP 0
    # 000056  POP_JUMP_IF_FALSE 34 (to 68)
    # 000058  LOAD_FAST 4 (module_name)
    # 000060  POP_BLOCK
    # 000062  ROT_TWO
    # 000064  POP_TOP
    # 000066  RETURN_VALUE
    # 000068  POP_BLOCK
    # 000070  JUMP_ABSOLUTE 2 (to 4)
    # 000072  DUP_TOP
    # 000074  LOAD_GLOBAL 0 (AttributeError)
    # 000076  JUMP_IF_NOT_EXC_MATCH 44 (to 88)
    # 000078  POP_TOP
    # 000080  POP_TOP
    # 000082  POP_TOP
    # 000084  POP_EXCEPT
    # 000086  JUMP_ABSOLUTE 2 (to 4)
    # 000088  RERAISE 0
    # 000090  LOAD_CONST 1 (__main__)
    # 000092  RETURN_VALUE
def try_if(jobs, run, log):
    for job in jobs:
        try:
            if run(job):
                log(job)
            continue
        except AttributeError:
            continue
        else:
            break
    return None
def try_if_else(jobs, run, log):
    for job in jobs:
        try:
            if run(job):
                log(job)
            else:
                run(log)
        except AttributeError:
            continue
    return None
def else_if(jobs, run, log):
    for job in jobs:
        try:
            held = run(job)
        except Exception as error:
            raise TypeError(job) from error
        if not held:
            log(job)
    return jobs
def else_if_pass(jobs, run, log):
    for job in jobs:
        try:
            held = run(job)
        except Exception:
            continue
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
