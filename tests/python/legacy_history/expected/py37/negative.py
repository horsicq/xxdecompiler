# INCOMPLETE Python module; marked fallback bodies are not recovered source
def dead_store():
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.7, first line 3; 12 code bytes
    # 000000  LOAD_GLOBAL 0 (ValueError) | 000002  RAISE_VARARGS 1 | 000004  LOAD_CONST 1 (73) | 000006  STORE_FAST 0 (hidden) | 000008  LOAD_CONST 0 (None) | 000010  RETURN_VALUE | 
def folded_arithmetic():
    return 38
def signed_zero(flag, consume):
    if flag:
        consume((-0.0, 0.0))
    else:
        consume((1.0, 2.0))
    return None
def empty_cycle(trigger):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # legacy dead backward edge has no live loop-header provenance
    ...
    # CPython 3.7, first line 19; 20 code bytes
    # 000000  SETUP_LOOP 14 (to 16) | 000002  LOAD_FAST 0 (trigger) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  LOAD_GLOBAL 0 (RuntimeError) | 000010  RAISE_VARARGS 1 | 000012  JUMP_ABSOLUTE 2 (to 2) | 000014  POP_BLOCK | 000016  LOAD_CONST 0 (None) | 000018  RETURN_VALUE | 
def expanded_call(flag, factory, keywords):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # legacy empty positional tuple needs expanded-call compiler-history recovery
    ...
    # CPython 3.7, first line 25; 22 code bytes
    # 000000  LOAD_FAST 0 (flag) | 000002  POP_JUMP_IF_FALSE 14 (to 14) | 000004  LOAD_FAST 1 (factory) | 000006  BUILD_TUPLE 0 | 000008  LOAD_FAST 2 (keywords) | 000010  CALL_FUNCTION_EX 1 | 000012  RETURN_VALUE | 000014  LOAD_GLOBAL 0 (ValueError) | 000016  RAISE_VARARGS 1 | 000018  LOAD_CONST 0 (None) | 000020  RETURN_VALUE | 
def wide_folded_table():
    table = {('alpha', 0): [('alpha', 0)], ('alpha', 1): [('alpha', 1)], ('beta', 0): [('beta', 0)], ('beta', 1): [('beta', 1)], ('gamma', 0): [('gamma', 0)], ('gamma', 1): [('gamma', 1)], ('delta', 0): [('delta', 0)], ('delta', 1): [('delta', 1)], ('epsilon', 0): [('epsilon', 0)], ('epsilon', 1): [('epsilon', 1)], ('zeta', 0): [('zeta', 0)], ('zeta', 1): [('zeta', 1)], ('eta', 0): [('eta', 0)], ('eta', 1): [('eta', 1)], ('theta', 0): [('theta', 0)], ('theta', 1): [('theta', 1)], ('iota', 0): [('iota', 0)], ('iota', 1): [('iota', 1)], ('kappa', 0): [('kappa', 0)], ('kappa', 1): [('kappa', 1)], ('lambda_', 0): [('lambda_', 0)], ('lambda_', 1): [('lambda_', 1)], ('mu', 0): [('mu', 0)], ('mu', 1): [('mu', 1)]}
    return table
