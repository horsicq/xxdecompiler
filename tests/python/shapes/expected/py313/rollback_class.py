# INCOMPLETE Python module; marked fallback bodies are not recovered source
class Rollback:
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source constant/expression/signature is not faithfully representable
    ...
    # CPython 3.13, first line 3; 44 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_NAME 0 (__name__)
    # 000004  STORE_NAME 1 (__module__)
    # 000006  LOAD_CONST 0 (Rollback)
    # 000008  STORE_NAME 2 (__qualname__)
    # 000010  LOAD_CONST 1 (3)
    # 000012  STORE_NAME 3 (__firstlineno__)
    # 000014  LOAD_BUILD_CLASS
    # 000016  PUSH_NULL
    # 000018  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000020  MAKE_FUNCTION
    # 000022  LOAD_CONST 3 (Surviving)
    # 000024  CALL 2
    # 000032  STORE_NAME 4 (Surviving)
    # 000034  LOAD_CONST 4 (-0)
    # 000036  STORE_NAME 5 (unavailable)
    # 000038  LOAD_CONST 5 (<marshal kind 14, count 0>)
    # 000040  STORE_NAME 6 (__static_attributes__)
    # 000042  RETURN_CONST 6 (None)
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    class Surviving:
        value = 179
