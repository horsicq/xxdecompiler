# INCOMPLETE Python module; marked fallback bodies are not recovered source
class Rollback:
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source constant/expression/signature is not faithfully representable
    ...
    # CPython 3.11, first line 3; 44 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_NAME 0 (__name__)
    # 000004  STORE_NAME 1 (__module__)
    # 000006  LOAD_CONST 0 (Rollback)
    # 000008  STORE_NAME 2 (__qualname__)
    # 000010  PUSH_NULL
    # 000012  LOAD_BUILD_CLASS
    # 000014  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000016  MAKE_FUNCTION 0
    # 000018  LOAD_CONST 2 (Surviving)
    # 000020  PRECALL 2
    # 000024  CALL 2
    # 000034  STORE_NAME 3 (Surviving)
    # 000036  LOAD_CONST 3 (-0)
    # 000038  STORE_NAME 4 (unavailable)
    # 000040  LOAD_CONST 4 (None)
    # 000042  RETURN_VALUE
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    class Surviving:
        value = 179
