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
    for job in jobs:
        try:
            if run(job):
                log(job)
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
        if held:
            continue
        log(job)
    return jobs
def else_if_pass(jobs, run, log):
    for job in jobs:
        try:
            held = run(job)
        except Exception:
            continue
        if held:
            continue
        log(job)
    return jobs
def genexpr_filter(jobs, run, log):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        log = None
    # CPython 3.12, first line 65; 38 code bytes
    # 000000  MAKE_CELL 2 (log)
    # 000002  RESUME 0
    # 000004  PUSH_NULL
    # 000006  LOAD_FAST 1 (run)
    # 000008  LOAD_CLOSURE 2 (log)
    # 000010  BUILD_TUPLE 1
    # 000012  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000014  MAKE_FUNCTION 8 (closure)
    # 000016  LOAD_FAST 0 (jobs)
    # 000018  GET_ITER
    # 000020  CALL 0
    # 000028  CALL 1
    # 000036  RETURN_VALUE
    # child definition: creation site unknown inside fallback
    # genexpr_filter.<locals>.<genexpr>
    # CPython 3.12, first line 66; 42 code bytes
    # 000000  COPY_FREE_VARS 1
    # 000002  RETURN_GENERATOR
    # 000004  POP_TOP
    # 000006  RESUME 0
    # 000008  LOAD_FAST 0 (.0)
    # 000010  FOR_ITER 10 (to 34)
    # 000014  STORE_FAST 1 (job)
    # 000016  LOAD_FAST 1 (job)
    # 000018  POP_JUMP_IF_FALSE 6 (to 32)
    # 000020  LOAD_DEREF 2 (log)
    # 000022  POP_JUMP_IF_FALSE 4 (to 32)
    # 000024  LOAD_FAST 1 (job)
    # 000026  YIELD_VALUE 1
    # 000028  RESUME 1
    # 000030  POP_TOP
    # 000032  JUMP_BACKWARD 12 (to 10)
    # 000034  END_FOR
    # 000036  RETURN_CONST 0 (None)
    # 000038  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000040  RERAISE 1
    # exception table: 4 encoded bytes (validated)
    # exception bytes +0: 83 10 13 01
def listcomp_filter(jobs, run, log):
    return [job
     for job in jobs
     if job and log(job)]
def listcomp_in_loop(jobs, run, log):
    for job in jobs:
        held = [part
         for part in job
         if part and log(part)]
        run(held)
    return None
def getter_loop(self, names):
    for getter in names:
        m = self.match(getter)
        if not (m and callable(getattr(self, getter))):
            continue
        self.data[m.group('name')] = None
    return None
