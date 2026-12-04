# INCOMPLETE Python module; marked fallback bodies are not recovered source
def implication(first, second, render):
    if first:
        assert render(second)
    return None
def conjunction(first, second):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.9, first line 7; 16 code bytes
    # 000000  LOAD_FAST 0 (first) | 000002  POP_JUMP_IF_FALSE 8 (to 8) | 000004  LOAD_FAST 1 (second) | 000006  POP_JUMP_IF_TRUE 12 (to 12) | 000008  LOAD_ASSERTION_ERROR | 000010  RAISE_VARARGS 1 | 000012  LOAD_FAST 1 (second) | 000014  RETURN_VALUE | 
def guarded(content, kind):
    if content is not None:
        assert isinstance(content, kind), repr(content)
    return content
def following(value):
    return value * 41
