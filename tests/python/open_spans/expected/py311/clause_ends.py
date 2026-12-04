# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Tests at the end of a protected clause inside a loop.'
def collect(actions, groups, seen, slots):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.11, first line 6; 324 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (groups)
    # 000004  GET_ITER
    # 000006  FOR_ITER 156 (to 320)
    # 000008  STORE_FAST 4 (group)
    # 000010  LOAD_FAST 4 (group)
    # 000012  LOAD_ATTR 0 (members)
    # 000022  POP_JUMP_FORWARD_IF_TRUE 15 (to 54)
    # 000024  LOAD_GLOBAL 3 (NULL + ValueError)
    # 000036  LOAD_FAST 4 (group)
    # 000038  PRECALL 1
    # 000042  CALL 1
    # 000052  RAISE_VARARGS 1
    # 000054  LOAD_FAST 4 (group)
    # 000056  LOAD_ATTR 2 (hidden)
    # 000066  POP_JUMP_FORWARD_IF_FALSE 1 (to 70)
    # 000068  JUMP_BACKWARD 32 (to 6)
    # 000070  NOP
    # 000072  LOAD_FAST 0 (actions)
    # 000074  LOAD_METHOD 3 (index)
    # 000096  LOAD_FAST 4 (group)
    # 000098  LOAD_ATTR 0 (members)
    # 000108  LOAD_CONST 1 (0)
    # 000110  BINARY_SUBSCR
    # 000120  PRECALL 1
    # 000124  CALL 1
    # 000134  STORE_FAST 5 (start)
    # 000136  LOAD_FAST 5 (start)
    # 000138  LOAD_GLOBAL 9 (NULL + len)
    # 000150  LOAD_FAST 4 (group)
    # 000152  LOAD_ATTR 0 (members)
    # 000162  PRECALL 1
    # 000166  CALL 1
    # 000176  BINARY_OP 0 (+)
    # 000180  STORE_FAST 6 (end)
    # 000182  LOAD_FAST 0 (actions)
    # 000184  LOAD_FAST 5 (start)
    # 000186  LOAD_FAST 6 (end)
    # 000188  BUILD_SLICE 2
    # 000190  BINARY_SUBSCR
    # 000200  LOAD_FAST 4 (group)
    # 000202  LOAD_ATTR 0 (members)
    # 000212  COMPARE_OP 2 (==)
    # 000218  POP_JUMP_FORWARD_IF_FALSE 33 (to 286)
    # 000220  LOAD_FAST 2 (seen)
    # 000222  LOAD_METHOD 5 (update)
    # 000244  LOAD_FAST 4 (group)
    # 000246  LOAD_ATTR 0 (members)
    # 000256  PRECALL 1
    # 000260  CALL 1
    # 000270  POP_TOP
    # 000272  LOAD_FAST 4 (group)
    # 000274  LOAD_FAST 3 (slots)
    # 000276  LOAD_FAST 5 (start)
    # 000278  LOAD_FAST 6 (end)
    # 000280  BUILD_TUPLE 2
    # 000282  STORE_SUBSCR
    # 000286  JUMP_BACKWARD 141 (to 6)
    # 000288  PUSH_EXC_INFO
    # 000290  LOAD_GLOBAL 2 (ValueError)
    # 000302  CHECK_EXC_MATCH
    # 000304  POP_JUMP_FORWARD_IF_FALSE 3 (to 312)
    # 000306  POP_TOP
    # 000308  POP_EXCEPT
    # 000310  JUMP_BACKWARD 153 (to 6)
    # 000312  RERAISE 0
    # 000314  COPY 3
    # 000316  POP_EXCEPT
    # 000318  RERAISE 1
    # 000320  LOAD_FAST 3 (slots)
    # 000322  RETURN_VALUE
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: a4 20 42 10 02 c2 10 0a 42 1d 05 c2 1c 01 42 1d
    # exception bytes +16: 05
def collect_flat(actions, groups, seen, slots):
    for group in groups:
        try:
            start = actions.index(group.members[0])
        except ValueError:
            continue
        end = start + len(group.members)
        if actions[start:end] == group.members:
            seen.update(group.members)
            slots[start, end] = group
    return slots
def first_signature(order, build):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.11, first line 37; 94 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (order)
    # 000004  GET_ITER
    # 000006  FOR_ITER 41 (to 90)
    # 000008  STORE_FAST 2 (base)
    # 000010  NOP
    # 000012  LOAD_FAST 2 (base)
    # 000014  LOAD_ATTR 0 (signature_text)
    # 000024  STORE_FAST 3 (text)
    # 000026  LOAD_FAST 3 (text)
    # 000028  POP_JUMP_FORWARD_IF_FALSE 13 (to 56)
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 1 (build)
    # 000034  LOAD_FAST 3 (text)
    # 000036  PRECALL 1
    # 000040  CALL 1
    # 000050  SWAP 2
    # 000052  POP_TOP
    # 000054  RETURN_VALUE
    # 000056  JUMP_BACKWARD 26 (to 6)
    # 000058  PUSH_EXC_INFO
    # 000060  LOAD_GLOBAL 2 (AttributeError)
    # 000072  CHECK_EXC_MATCH
    # 000074  POP_JUMP_FORWARD_IF_FALSE 3 (to 82)
    # 000076  POP_TOP
    # 000078  POP_EXCEPT
    # 000080  JUMP_BACKWARD 38 (to 6)
    # 000082  RERAISE 0
    # 000084  COPY 3
    # 000086  POP_EXCEPT
    # 000088  RERAISE 1
    # 000090  LOAD_CONST 0 (None)
    # 000092  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 86 07 1d 02 9d 0a 2a 05 a9 01 2a 05
def note_signatures(order, build):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.11, first line 49; 90 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (order)
    # 000004  GET_ITER
    # 000006  FOR_ITER 39 (to 86)
    # 000008  STORE_FAST 2 (base)
    # 000010  NOP
    # 000012  LOAD_FAST 2 (base)
    # 000014  LOAD_ATTR 0 (signature_text)
    # 000024  STORE_FAST 3 (text)
    # 000026  LOAD_FAST 3 (text)
    # 000028  POP_JUMP_FORWARD_IF_FALSE 11 (to 52)
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 1 (build)
    # 000034  LOAD_FAST 3 (text)
    # 000036  PRECALL 1
    # 000040  CALL 1
    # 000050  POP_TOP
    # 000052  JUMP_BACKWARD 24 (to 6)
    # 000054  PUSH_EXC_INFO
    # 000056  LOAD_GLOBAL 2 (AttributeError)
    # 000068  CHECK_EXC_MATCH
    # 000070  POP_JUMP_FORWARD_IF_FALSE 3 (to 78)
    # 000072  POP_TOP
    # 000074  POP_EXCEPT
    # 000076  JUMP_BACKWARD 36 (to 6)
    # 000078  RERAISE 0
    # 000080  COPY 3
    # 000082  POP_EXCEPT
    # 000084  RERAISE 1
    # 000086  LOAD_CONST 0 (None)
    # 000088  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 86 07 1b 02 9b 0a 28 05 a7 01 28 05
