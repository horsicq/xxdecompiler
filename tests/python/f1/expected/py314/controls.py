# INCOMPLETE Python module; marked fallback bodies are not recovered source
def whichmodule(obj, name, modules, get):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 7; 152 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 2 (modules)
    # 000004  GET_ITER
    # 000006  FOR_ITER 49 (to 108)
    # 000010  UNPACK_SEQUENCE 2
    # 000014  STORE_FAST_STORE_FAST 69 (module_name, module)
    # 000016  LOAD_FAST_BORROW 4 (module_name)
    # 000018  LOAD_CONST 0 (__main__)
    # 000020  COMPARE_OP 88 (bool(==))
    # 000024  POP_JUMP_IF_TRUE 12 (to 52)
    # 000028  NOT_TAKEN
    # 000030  LOAD_FAST_BORROW 4 (module_name)
    # 000032  LOAD_CONST 1 (__mp_main__)
    # 000034  COMPARE_OP 88 (bool(==))
    # 000038  POP_JUMP_IF_TRUE 5 (to 52)
    # 000042  NOT_TAKEN
    # 000044  LOAD_FAST_BORROW 5 (module)
    # 000046  POP_JUMP_IF_NOT_NONE 3 (to 56)
    # 000050  NOT_TAKEN
    # 000052  JUMP_BACKWARD 25 (to 6)
    # 000056  NOP
    # 000058  LOAD_FAST_BORROW 3 (get)
    # 000060  PUSH_NULL
    # 000062  LOAD_FAST_BORROW_LOAD_FAST_BORROW 81 (module, name)
    # 000064  CALL 2
    # 000072  LOAD_SMALL_INT 0
    # 000074  BINARY_OP 26 ([])
    # 000086  LOAD_FAST_BORROW 0 (obj)
    # 000088  IS_OP 0 (is)
    # 000090  POP_JUMP_IF_FALSE 5 (to 104)
    # 000094  NOT_TAKEN
    # 000096  LOAD_FAST_BORROW 4 (module_name)
    # 000098  SWAP 2
    # 000100  POP_TOP
    # 000102  RETURN_VALUE
    # 000104  JUMP_BACKWARD 51 (to 6)
    # 000108  END_FOR
    # 000110  POP_ITER
    # 000112  LOAD_CONST 0 (__main__)
    # 000114  RETURN_VALUE
    # 000116  PUSH_EXC_INFO
    # 000118  LOAD_GLOBAL 0 (AttributeError)
    # 000128  CHECK_EXC_MATCH
    # 000130  POP_JUMP_IF_FALSE 5 (to 144)
    # 000134  NOT_TAKEN
    # 000136  POP_TOP
    # 000138  POP_EXCEPT
    # 000140  JUMP_BACKWARD 69 (to 6)
    # 000144  RERAISE 0
    # 000146  COPY 3
    # 000148  POP_EXCEPT
    # 000150  RERAISE 1
    # exception table: 15 encoded bytes (validated)
    # exception bytes +0: 9d 14 3a 02 ba 0b 41 09 05 c1 08 01 41 09 05
def try_if(jobs, run, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 21; 110 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 28 (to 66)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST_BORROW 3 (job)
    # 000020  CALL 1
    # 000028  TO_BOOL
    # 000036  POP_JUMP_IF_FALSE 11 (to 62)
    # 000040  NOT_TAKEN
    # 000042  LOAD_FAST_BORROW 2 (log)
    # 000044  PUSH_NULL
    # 000046  LOAD_FAST_BORROW 3 (job)
    # 000048  CALL 1
    # 000056  POP_TOP
    # 000058  JUMP_BACKWARD 28 (to 6)
    # 000062  JUMP_BACKWARD 30 (to 6)
    # 000066  END_FOR
    # 000068  POP_ITER
    # 000070  LOAD_CONST 0 (None)
    # 000072  RETURN_VALUE
    # 000074  PUSH_EXC_INFO
    # 000076  LOAD_GLOBAL 0 (AttributeError)
    # 000086  CHECK_EXC_MATCH
    # 000088  POP_JUMP_IF_FALSE 5 (to 102)
    # 000092  NOT_TAKEN
    # 000094  POP_TOP
    # 000096  POP_EXCEPT
    # 000098  JUMP_BACKWARD 48 (to 6)
    # 000102  RERAISE 0
    # 000104  COPY 3
    # 000106  POP_EXCEPT
    # 000108  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 16 25 02 a5 0b 34 05 b3 01 34 05
def try_if_else(jobs, run, log):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # protected suite has unproven line-dependent loop-jump coverage
    ...
    # CPython 3.14, first line 30; 126 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 36 (to 82)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST_BORROW 3 (job)
    # 000020  CALL 1
    # 000028  TO_BOOL
    # 000036  POP_JUMP_IF_FALSE 11 (to 62)
    # 000040  NOT_TAKEN
    # 000042  LOAD_FAST_BORROW 2 (log)
    # 000044  PUSH_NULL
    # 000046  LOAD_FAST_BORROW 3 (job)
    # 000048  CALL 1
    # 000056  POP_TOP
    # 000058  JUMP_BACKWARD 28 (to 6)
    # 000062  LOAD_FAST_BORROW 1 (run)
    # 000064  PUSH_NULL
    # 000066  LOAD_FAST_BORROW 2 (log)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  JUMP_BACKWARD 38 (to 6)
    # 000082  END_FOR
    # 000084  POP_ITER
    # 000086  LOAD_CONST 0 (None)
    # 000088  RETURN_VALUE
    # 000090  PUSH_EXC_INFO
    # 000092  LOAD_GLOBAL 0 (AttributeError)
    # 000102  CHECK_EXC_MATCH
    # 000104  POP_JUMP_IF_FALSE 5 (to 118)
    # 000108  NOT_TAKEN
    # 000110  POP_TOP
    # 000112  POP_EXCEPT
    # 000114  JUMP_BACKWARD 56 (to 6)
    # 000118  RERAISE 0
    # 000120  COPY 3
    # 000122  POP_EXCEPT
    # 000124  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 87 16 2d 02 9f 08 2d 02 ad 0b 3c 05 bb 01 3c 05
def else_if(jobs, run, log):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # 3.14 borrowed-load flags disagree with the recovered statement layout (offset 74)
    ...
    # CPython 3.14, first line 41; 140 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 30 (to 70)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST_BORROW 3 (job)
    # 000020  CALL 1
    # 000028  STORE_FAST 4 (held)
    # 000030  LOAD_FAST_BORROW 4 (held)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_TRUE 11 (to 66)
    # 000044  NOT_TAKEN
    # 000046  LOAD_FAST_BORROW 2 (log)
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST_BORROW 3 (job)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  JUMP_BACKWARD 30 (to 6)
    # 000066  JUMP_BACKWARD 32 (to 6)
    # 000070  END_FOR
    # 000072  POP_ITER
    # 000074  LOAD_FAST_BORROW 0 (jobs)
    # 000076  RETURN_VALUE
    # 000078  PUSH_EXC_INFO
    # 000080  LOAD_GLOBAL 0 (Exception)
    # 000090  CHECK_EXC_MATCH
    # 000092  POP_JUMP_IF_FALSE 18 (to 132)
    # 000096  NOT_TAKEN
    # 000098  STORE_FAST 5 (error)
    # 000100  LOAD_GLOBAL 3 (TypeError + NULL)
    # 000110  LOAD_FAST 3 (job)
    # 000112  CALL 1
    # 000120  LOAD_FAST 5 (error)
    # 000122  RAISE_VARARGS 2
    # 000124  LOAD_CONST 0 (None)
    # 000126  STORE_FAST 5 (error)
    # 000128  DELETE_FAST 5 (error)
    # 000130  RERAISE 1
    # 000132  RERAISE 0
    # 000134  COPY 3
    # 000136  POP_EXCEPT
    # 000138  RERAISE 1
    # exception table: 18 encoded bytes (validated)
    # exception bytes +0: 87 08 27 02 a7 0b 41 03 05 b2 0c 3e 05 be 05 41
    # exception bytes +16: 03 05
def else_if_pass(jobs, run, log):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # 3.14 borrowed-load flags disagree with the recovered statement layout (offset 74)
    ...
    # CPython 3.14, first line 53; 114 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (jobs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 30 (to 70)
    # 000010  STORE_FAST 3 (job)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 1 (run)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST_BORROW 3 (job)
    # 000020  CALL 1
    # 000028  STORE_FAST 4 (held)
    # 000030  LOAD_FAST_BORROW 4 (held)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_TRUE 11 (to 66)
    # 000044  NOT_TAKEN
    # 000046  LOAD_FAST_BORROW 2 (log)
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST_BORROW 3 (job)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  JUMP_BACKWARD 30 (to 6)
    # 000066  JUMP_BACKWARD 32 (to 6)
    # 000070  END_FOR
    # 000072  POP_ITER
    # 000074  LOAD_FAST_BORROW 0 (jobs)
    # 000076  RETURN_VALUE
    # 000078  PUSH_EXC_INFO
    # 000080  LOAD_GLOBAL 0 (Exception)
    # 000090  CHECK_EXC_MATCH
    # 000092  POP_JUMP_IF_FALSE 5 (to 106)
    # 000096  NOT_TAKEN
    # 000098  POP_TOP
    # 000100  POP_EXCEPT
    # 000102  JUMP_BACKWARD 50 (to 6)
    # 000106  RERAISE 0
    # 000108  COPY 3
    # 000110  POP_EXCEPT
    # 000112  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 27 02 a7 0b 36 05 b5 01 36 05
def genexpr_filter(jobs, run, log):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        log = None
    # CPython 3.14, first line 65; 40 code bytes
    # 000000  MAKE_CELL 2 (log)
    # 000002  RESUME 0
    # 000004  LOAD_FAST_BORROW 1 (run)
    # 000006  PUSH_NULL
    # 000008  LOAD_FAST_BORROW 2 (log)
    # 000010  BUILD_TUPLE 1
    # 000012  LOAD_CONST 0 (<marshal kind 19, count 0>)
    # 000014  MAKE_FUNCTION
    # 000016  SET_FUNCTION_ATTRIBUTE 8 (closure)
    # 000018  LOAD_FAST_BORROW 0 (jobs)
    # 000020  GET_ITER
    # 000022  CALL 0
    # 000030  CALL 1
    # 000038  RETURN_VALUE
    # FALLBACK code-child placeholder; body and creation site unknown
    # <genexpr>
    (None for _opaque_item in ())
def listcomp_filter(jobs, run, log):
    return [job for job in jobs
     if job if log(job)]
def listcomp_in_loop(jobs, run, log):
    for job in jobs:
        held = [part for part in job
         if part if log(part)]
        run(held)
    return None
def getter_loop(self, names):
    for getter in names:
        m = self.match(getter)
        if not (m and callable(getattr(self, getter))):
            continue
        self.data[m.group('name')] = None
    return None
