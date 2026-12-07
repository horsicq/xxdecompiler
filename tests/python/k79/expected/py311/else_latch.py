# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K79 fixture (else_latch): original examples; compiled, never executed.'
def copy_attributes(target, source, names):
    for name in names:
        try:
            value = getattr(source, name)
        except AttributeError:
            continue
        else:
            setattr(target, name, value)
    return target
def check_classes(classes, key, shadowed, missing):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 17; 174 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (classes)
    # 000004  GET_ITER
    # 000006  FOR_ITER 81 (to 170)
    # 000008  STORE_FAST 4 (entry)
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 2 (shadowed)
    # 000014  LOAD_FAST 4 (entry)
    # 000016  PRECALL 1
    # 000020  CALL 1
    # 000030  POP_JUMP_FORWARD_IF_FALSE 68 (to 168)
    # 000032  NOP
    # 000034  LOAD_FAST 4 (entry)
    # 000036  LOAD_ATTR 0 (table)
    # 000046  LOAD_FAST 1 (key)
    # 000048  BINARY_SUBSCR
    # 000058  STORE_FAST 5 (value)
    # 000060  LOAD_FAST 4 (entry)
    # 000062  COPY 1
    # 000064  LOAD_ATTR 1 (hits)
    # 000074  LOAD_CONST 1 (1)
    # 000076  BINARY_OP 13 (+=)
    # 000080  SWAP 2
    # 000082  STORE_ATTR 1 (hits)
    # 000092  LOAD_FAST 3 (missing)
    # 000094  LOAD_METHOD 2 (discard)
    # 000116  LOAD_FAST 5 (value)
    # 000118  PRECALL 1
    # 000122  CALL 1
    # 000132  POP_TOP
    # 000134  JUMP_BACKWARD 65 (to 6)
    # 000136  PUSH_EXC_INFO
    # 000138  LOAD_GLOBAL 6 (KeyError)
    # 000150  CHECK_EXC_MATCH
    # 000152  POP_JUMP_FORWARD_IF_FALSE 3 (to 160)
    # 000154  POP_TOP
    # 000156  POP_EXCEPT
    # 000158  JUMP_BACKWARD 77 (to 6)
    # 000160  RERAISE 0
    # 000162  COPY 3
    # 000164  POP_EXCEPT
    # 000166  RERAISE 1
    # 000168  JUMP_BACKWARD 82 (to 6)
    # 000170  LOAD_FAST 3 (missing)
    # 000172  RETURN_VALUE
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 91 0d 41 04 02 c1 04 0a 41 11 05 c1 10 01 41 11
    # exception bytes +16: 05
def enable_all(numbers, lookup, report):
    for number in numbers:
        try:
            point = lookup(number)
        except ValueError as problem:
            report(problem)
            continue
        else:
            point.enable()
def count_hidden(group, seen, lookup):
    hidden = 0
    for action in group.actions:
        seen.add(action)
        if action.help is None:
            hidden += 1
    for name in group.names:
        try:
            value = lookup(name)
        except KeyError:
            continue
        else:
            seen.add(value)
    return hidden
def read_setting(source, names, default):
    try:
        value = source.setting
    except AttributeError:
        pass
    else:
        if value is not None:
            return value
    for name in names:
        try:
            value = source.lookup(name)
        except KeyError:
            continue
        else:
            default = value
    return default
