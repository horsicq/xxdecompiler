# INCOMPLETE Python module; marked fallback bodies are not recovered source
def dead_store():
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 3; 12 code bytes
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
    # CPython 3.9, first line 19; 16 code bytes
    # 000000  LOAD_FAST 0 (trigger) | 000002  CALL_FUNCTION 0 | 000004  POP_TOP | 000006  LOAD_GLOBAL 0 (RuntimeError) | 000008  RAISE_VARARGS 1 | 000010  JUMP_ABSOLUTE 0 (to 0) | 000012  LOAD_CONST 0 (None) | 000014  RETURN_VALUE | 
def expanded_call(flag, factory, keywords):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # legacy empty positional tuple needs expanded-call compiler-history recovery
    ...
    # CPython 3.9, first line 25; 26 code bytes
    # 000000  LOAD_FAST 0 (flag) | 000002  POP_JUMP_IF_FALSE 18 (to 18) | 000004  LOAD_FAST 1 (factory) | 000006  BUILD_TUPLE 0 | 000008  BUILD_MAP 0 | 000010  LOAD_FAST 2 (keywords) | 000012  DICT_MERGE 1 | 000014  CALL_FUNCTION_EX 1 | 000016  RETURN_VALUE | 000018  LOAD_GLOBAL 0 (ValueError) | 000020  RAISE_VARARGS 1 | 000022  LOAD_CONST 0 (None) | 000024  RETURN_VALUE | 
def wide_folded_table():
    table = {('alpha', 0): [('alpha', 0)], ('alpha', 1): [('alpha', 1)], ('beta', 0): [('beta', 0)], ('beta', 1): [('beta', 1)], ('gamma', 0): [('gamma', 0)], ('gamma', 1): [('gamma', 1)], ('delta', 0): [('delta', 0)], ('delta', 1): [('delta', 1)], ('epsilon', 0): [('epsilon', 0)], ('epsilon', 1): [('epsilon', 1)], ('zeta', 0): [('zeta', 0)], ('zeta', 1): [('zeta', 1)], ('eta', 0): [('eta', 0)], ('eta', 1): [('eta', 1)], ('theta', 0): [('theta', 0)], ('theta', 1): [('theta', 1)], ('iota', 0): [('iota', 0)], ('iota', 1): [('iota', 1)], ('kappa', 0): [('kappa', 0)], ('kappa', 1): [('kappa', 1)], ('lambda_', 0): [('lambda_', 0)], ('lambda_', 1): [('lambda_', 1)], ('mu', 0): [('mu', 0)], ('mu', 1): [('mu', 1)]}
    return table
