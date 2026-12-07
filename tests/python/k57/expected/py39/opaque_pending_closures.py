# INCOMPLETE Python module; marked fallback bodies are not recovered source
'I12: opaque protected generator parents that stay fallbacks: each finally\x0asuite changes the pending exit, which the 3.6-3.8 shared-cleanup plan and the\x0a3.9 suspension guard refuse. Compile only.'
def parameter_cell(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    if False:
        yield None
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        value = None
    # CPython 3.9, first line 8; 54 code bytes
    # 000000  LOAD_CLOSURE 0 (value) | 000002  BUILD_TUPLE 1 | 000004  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000006  LOAD_CONST 2 (parameter_cell.<locals>.parameter_child) | 000008  MAKE_FUNCTION 8 (closure) | 000010  STORE_FAST 1 (parameter_child) | 000012  SETUP_FINALLY 18 (to 32) | 000014  LOAD_FAST 1 (parameter_child) | 000016  YIELD_VALUE | 000018  POP_TOP | 000020  POP_BLOCK | 000022  LOAD_DEREF 0 (value) | 000024  POP_JUMP_IF_FALSE 50 (to 50) | 000026  LOAD_CONST 0 (None) | 000028  RETURN_VALUE | 000030  JUMP_FORWARD 18 (to 50) | 000032  LOAD_DEREF 0 (value) | 000034  POP_JUMP_IF_FALSE 48 (to 48) | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_TOP | 000042  POP_EXCEPT | 000044  LOAD_CONST 0 (None) | 000046  RETURN_VALUE | 000048  RERAISE | 000050  LOAD_CONST 0 (None) | 000052  RETURN_VALUE | 
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def parameter_child(delta):
        return value + delta
def assigned_cells(left, right):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    if False:
        yield None
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        captured_left = None
    if False:
        captured_right = None
    # CPython 3.9, first line 18; 66 code bytes
    # 000000  LOAD_FAST 0 (left) | 000002  STORE_DEREF 0 (captured_left) | 000004  LOAD_FAST 1 (right) | 000006  STORE_DEREF 1 (captured_right) | 000008  LOAD_CONST 4 (<marshal kind 14, count 1>) | 000010  LOAD_CLOSURE 0 (captured_left) | 000012  LOAD_CLOSURE 1 (captured_right) | 000014  BUILD_TUPLE 2 | 000016  LOAD_CONST 2 (<marshal kind 19, count 0>) | 000018  LOAD_CONST 3 (assigned_cells.<locals>.pair_child) | 000020  MAKE_FUNCTION 9 (defaults, closure) | 000022  STORE_FAST 2 (pair_child) | 000024  SETUP_FINALLY 18 (to 44) | 000026  LOAD_FAST 2 (pair_child) | 000028  YIELD_VALUE | 000030  POP_TOP | 000032  POP_BLOCK | 000034  LOAD_DEREF 0 (captured_left) | 000036  POP_JUMP_IF_FALSE 62 (to 62) | 000038  LOAD_CONST 0 (None) | 000040  RETURN_VALUE | 000042  JUMP_FORWARD 18 (to 62) | 000044  LOAD_DEREF 0 (captured_left) | 000046  POP_JUMP_IF_FALSE 60 (to 60) | 000048  POP_TOP | 000050  POP_TOP | 000052  POP_TOP | 000054  POP_EXCEPT | 000056  LOAD_CONST 0 (None) | 000058  RETURN_VALUE | 000060  RERAISE | 000062  LOAD_CONST 0 (None) | 000064  RETURN_VALUE | 
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def pair_child(delta):
        return captured_left + captured_right + delta
def nested_cells(value):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    if False:
        yield None
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        value = None
    # CPython 3.9, first line 30; 54 code bytes
    # 000000  LOAD_CLOSURE 0 (value) | 000002  BUILD_TUPLE 1 | 000004  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000006  LOAD_CONST 2 (nested_cells.<locals>.middle) | 000008  MAKE_FUNCTION 8 (closure) | 000010  STORE_FAST 1 (middle) | 000012  SETUP_FINALLY 18 (to 32) | 000014  LOAD_FAST 1 (middle) | 000016  YIELD_VALUE | 000018  POP_TOP | 000020  POP_BLOCK | 000022  LOAD_DEREF 0 (value) | 000024  POP_JUMP_IF_FALSE 50 (to 50) | 000026  LOAD_CONST 0 (None) | 000028  RETURN_VALUE | 000030  JUMP_FORWARD 18 (to 50) | 000032  LOAD_DEREF 0 (value) | 000034  POP_JUMP_IF_FALSE 48 (to 48) | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_TOP | 000042  POP_EXCEPT | 000044  LOAD_CONST 0 (None) | 000046  RETURN_VALUE | 000048  RERAISE | 000050  LOAD_CONST 0 (None) | 000052  RETURN_VALUE | 
    # FALLBACK detached definition; defaults, annotations, decorators and bases unknown
    def middle(delta):
        # FALLBACK code object 6; creation site recovered; body unavailable
        # finally cleanup requires P8 pending-exit recovery
        ...
        if False:
            yield None
        if False:
            value
        # opaque compiler bindings only; cell values and creation facts remain unknown
        if False:
            adjusted = None
        # CPython 3.9, first line 31; 64 code bytes
        # 000000  LOAD_DEREF 1 (value) | 000002  LOAD_FAST 0 (delta) | 000004  BINARY_ADD | 000006  STORE_DEREF 0 (adjusted) | 000008  LOAD_CLOSURE 0 (adjusted) | 000010  LOAD_CLOSURE 1 (value) | 000012  BUILD_TUPLE 2 | 000014  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000016  LOAD_CONST 2 (nested_cells.<locals>.middle.<locals>.leaf) | 000018  MAKE_FUNCTION 8 (closure) | 000020  STORE_FAST 1 (leaf) | 000022  SETUP_FINALLY 18 (to 42) | 000024  LOAD_FAST 1 (leaf) | 000026  YIELD_VALUE | 000028  POP_TOP | 000030  POP_BLOCK | 000032  LOAD_DEREF 0 (adjusted) | 000034  POP_JUMP_IF_FALSE 60 (to 60) | 000036  LOAD_CONST 0 (None) | 000038  RETURN_VALUE | 000040  JUMP_FORWARD 18 (to 60) | 000042  LOAD_DEREF 0 (adjusted) | 000044  POP_JUMP_IF_FALSE 58 (to 58) | 000046  POP_TOP | 000048  POP_TOP | 000050  POP_TOP | 000052  POP_EXCEPT | 000054  LOAD_CONST 0 (None) | 000056  RETURN_VALUE | 000058  RERAISE | 000060  LOAD_CONST 0 (None) | 000062  RETURN_VALUE | 
        # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
        def leaf(amount):
            return value + adjusted + amount
