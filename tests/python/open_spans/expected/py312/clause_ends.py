# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Tests at the end of a protected clause inside a loop.'
def collect(actions, groups, seen, slots):
    for group in groups:
        if not group.members:
            raise ValueError(group)
        if group.hidden:
            continue
        try:
            start = actions.index(group.members[0])
        except ValueError:
            continue
        end = start + len(group.members)
        if not actions[start:end] == group.members:
            continue
        seen.update(group.members)
        slots[start, end] = group
    return slots
def collect_flat(actions, groups, seen, slots):
    for group in groups:
        try:
            start = actions.index(group.members[0])
        except ValueError:
            continue
        end = start + len(group.members)
        if not actions[start:end] == group.members:
            continue
        seen.update(group.members)
        slots[start, end] = group
    return slots
def first_signature(order, build):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.12, first line 37; 98 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (order)
    # 000004  GET_ITER
    # 000006  FOR_ITER 27 (to 64)
    # 000010  STORE_FAST 2 (base)
    # 000012  NOP
    # 000014  LOAD_FAST 2 (base)
    # 000016  LOAD_ATTR 0 (signature_text)
    # 000036  STORE_FAST 3 (text)
    # 000038  LOAD_FAST 3 (text)
    # 000040  POP_JUMP_IF_TRUE 1 (to 44)
    # 000042  JUMP_BACKWARD 19 (to 6)
    # 000044  PUSH_NULL
    # 000046  LOAD_FAST 1 (build)
    # 000048  LOAD_FAST 3 (text)
    # 000050  CALL 1
    # 000058  SWAP 2
    # 000060  POP_TOP
    # 000062  RETURN_VALUE
    # 000064  END_FOR
    # 000066  RETURN_CONST 0 (None)
    # 000068  PUSH_EXC_INFO
    # 000070  LOAD_GLOBAL 2 (AttributeError)
    # 000080  CHECK_EXC_MATCH
    # 000082  POP_JUMP_IF_FALSE 3 (to 90)
    # 000084  POP_TOP
    # 000086  POP_EXCEPT
    # 000088  JUMP_BACKWARD 42 (to 6)
    # 000090  RERAISE 0
    # 000092  COPY 3
    # 000094  POP_EXCEPT
    # 000096  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 0c 22 02 a2 09 2e 05 ad 01 2e 05
def note_signatures(order, build):
    for base in order:
        try:
            text = base.signature_text
        except AttributeError:
            continue
        if not text:
            continue
        build(text)
