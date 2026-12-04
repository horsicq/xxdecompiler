# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Tests at the end of a protected clause inside a loop.'
def collect(actions, groups, seen, slots):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # protected loop tail keeps an unproven clause-end latch
    ...
    # CPython 3.13, first line 6; 366 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (groups)
    # 000004  GET_ITER
    # 000006  FOR_ITER 157 (to 324)
    # 000010  STORE_FAST 4 (group)
    # 000012  LOAD_FAST 4 (group)
    # 000014  LOAD_ATTR 0 (members)
    # 000034  TO_BOOL
    # 000042  POP_JUMP_IF_TRUE 11 (to 68)
    # 000046  LOAD_GLOBAL 3 (ValueError + NULL)
    # 000056  LOAD_FAST 4 (group)
    # 000058  CALL 1
    # 000066  RAISE_VARARGS 1
    # 000068  LOAD_FAST 4 (group)
    # 000070  LOAD_ATTR 4 (hidden)
    # 000090  TO_BOOL
    # 000098  POP_JUMP_IF_FALSE 2 (to 106)
    # 000102  JUMP_BACKWARD 50 (to 6)
    # 000106  NOP
    # 000108  LOAD_FAST 0 (actions)
    # 000110  LOAD_ATTR 7 (index + NULL|self)
    # 000130  LOAD_FAST 4 (group)
    # 000132  LOAD_ATTR 0 (members)
    # 000152  LOAD_CONST 1 (0)
    # 000154  BINARY_SUBSCR
    # 000158  CALL 1
    # 000166  STORE_FAST 5 (start)
    # 000168  LOAD_FAST 5 (start)
    # 000170  LOAD_GLOBAL 9 (len + NULL)
    # 000180  LOAD_FAST 4 (group)
    # 000182  LOAD_ATTR 0 (members)
    # 000202  CALL 1
    # 000210  BINARY_OP 0 (+)
    # 000214  STORE_FAST 6 (end)
    # 000216  LOAD_FAST_LOAD_FAST 5 (actions, start)
    # 000218  LOAD_FAST 6 (end)
    # 000220  BINARY_SLICE
    # 000222  LOAD_FAST 4 (group)
    # 000224  LOAD_ATTR 0 (members)
    # 000244  COMPARE_OP 88 (bool(==))
    # 000248  POP_JUMP_IF_FALSE 34 (to 320)
    # 000252  LOAD_FAST 2 (seen)
    # 000254  LOAD_ATTR 11 (update + NULL|self)
    # 000274  LOAD_FAST 4 (group)
    # 000276  LOAD_ATTR 0 (members)
    # 000296  CALL 1
    # 000304  POP_TOP
    # 000306  LOAD_FAST_LOAD_FAST 67 (group, slots)
    # 000308  LOAD_FAST_LOAD_FAST 86 (start, end)
    # 000310  BUILD_TUPLE 2
    # 000312  STORE_SUBSCR
    # 000316  JUMP_BACKWARD 157 (to 6)
    # 000320  JUMP_BACKWARD 159 (to 6)
    # 000324  END_FOR
    # 000326  POP_TOP
    # 000328  LOAD_FAST 3 (slots)
    # 000330  RETURN_VALUE
    # 000332  PUSH_EXC_INFO
    # 000334  LOAD_GLOBAL 2 (ValueError)
    # 000344  CHECK_EXC_MATCH
    # 000346  POP_JUMP_IF_FALSE 4 (to 358)
    # 000350  POP_TOP
    # 000352  POP_EXCEPT
    # 000354  JUMP_BACKWARD 176 (to 6)
    # 000358  RERAISE 0
    # 000360  COPY 3
    # 000362  POP_EXCEPT
    # 000364  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: b6 1e 42 26 02 c2 26 0a 42 34 05 c2 33 01 42 34
    # exception bytes +16: 05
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
    # CPython 3.13, first line 37; 116 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (order)
    # 000004  GET_ITER
    # 000006  FOR_ITER 33 (to 76)
    # 000010  STORE_FAST 2 (base)
    # 000012  NOP
    # 000014  LOAD_FAST 2 (base)
    # 000016  LOAD_ATTR 0 (signature_text)
    # 000036  STORE_FAST 3 (text)
    # 000038  LOAD_FAST 3 (text)
    # 000040  TO_BOOL
    # 000048  POP_JUMP_IF_FALSE 10 (to 72)
    # 000052  LOAD_FAST 1 (build)
    # 000054  PUSH_NULL
    # 000056  LOAD_FAST 3 (text)
    # 000058  CALL 1
    # 000066  SWAP 2
    # 000068  POP_TOP
    # 000070  RETURN_VALUE
    # 000072  JUMP_BACKWARD 35 (to 6)
    # 000076  END_FOR
    # 000078  POP_TOP
    # 000080  RETURN_CONST 0 (None)
    # 000082  PUSH_EXC_INFO
    # 000084  LOAD_GLOBAL 2 (AttributeError)
    # 000094  CHECK_EXC_MATCH
    # 000096  POP_JUMP_IF_FALSE 4 (to 108)
    # 000100  POP_TOP
    # 000102  POP_EXCEPT
    # 000104  JUMP_BACKWARD 51 (to 6)
    # 000108  RERAISE 0
    # 000110  COPY 3
    # 000112  POP_EXCEPT
    # 000114  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 0c 29 02 a9 0a 37 05 b6 01 37 05
def note_signatures(order, build):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # protected loop tail keeps an unproven clause-end latch
    ...
    # CPython 3.13, first line 49; 116 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (order)
    # 000004  GET_ITER
    # 000006  FOR_ITER 33 (to 76)
    # 000010  STORE_FAST 2 (base)
    # 000012  NOP
    # 000014  LOAD_FAST 2 (base)
    # 000016  LOAD_ATTR 0 (signature_text)
    # 000036  STORE_FAST 3 (text)
    # 000038  LOAD_FAST 3 (text)
    # 000040  TO_BOOL
    # 000048  POP_JUMP_IF_FALSE 10 (to 72)
    # 000052  LOAD_FAST 1 (build)
    # 000054  PUSH_NULL
    # 000056  LOAD_FAST 3 (text)
    # 000058  CALL 1
    # 000066  POP_TOP
    # 000068  JUMP_BACKWARD 33 (to 6)
    # 000072  JUMP_BACKWARD 35 (to 6)
    # 000076  END_FOR
    # 000078  POP_TOP
    # 000080  RETURN_CONST 0 (None)
    # 000082  PUSH_EXC_INFO
    # 000084  LOAD_GLOBAL 2 (AttributeError)
    # 000094  CHECK_EXC_MATCH
    # 000096  POP_JUMP_IF_FALSE 4 (to 108)
    # 000100  POP_TOP
    # 000102  POP_EXCEPT
    # 000104  JUMP_BACKWARD 51 (to 6)
    # 000108  RERAISE 0
    # 000110  COPY 3
    # 000112  POP_EXCEPT
    # 000114  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 0c 29 02 a9 0a 37 05 b6 01 37 05
