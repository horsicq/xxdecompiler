# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f1(entries, d):
    for e in entries:
        try:
            c = d[e]
        except KeyError:
            continue
        g(c)
    return None
def f2(entries, d):
    for e in entries:
        if e:
            for s in e:
                try:
                    c = d[s]
                except KeyError:
                    continue
                g(c)
    return None
def f3(xs):
    for x in xs:
        try:
            g(x)
        except ValueError:
            pass
    return None
def f4(xs):
    for x in xs:
        try:
            g(x)
        except ValueError:
            break
    return None
def f5(entries, d):
    for e in entries:
        if e:
            try:
                c = d[e]
            except KeyError:
                continue
            g(c)
    return None
def f6(entries, d):
    for e in entries:
        if e:
            for s in e:
                g(s)
    return None
def f7(entries, d):
    if entries:
        for s in entries:
            try:
                c = d[s]
            except KeyError:
                continue
            g(c)
    return None
def f8(entries, d):
    for e in entries:
        if e:
            try:
                c = d[e]
            except KeyError:
                pass
    return None
def tail_test(xs, d):
    for x in xs:
        try:
            v = d[x]
        except KeyError:
            v = None
        if v:
            g(v)
    return None
def tail_test_while(n, d):
    while n:
        n -= 1
        try:
            v = d[n]
        except KeyError:
            continue
        if v:
            g(v)
    return None
def tail_test_else(xs, d):
    for x in xs:
        try:
            v = d[x]
        except KeyError:
            v = None
        if v:
            g(v)
            continue
        h(x)
    return None
def tail_test_in_try(xs, d):
    for x in xs:
        try:
            v = d[x]
            if v:
                g(v)
        except KeyError:
            pass
    return None
def tail_test_finally(xs, d):
    for x in xs:
        try:
            v = d[x]
        finally:
            h(x)
        if v:
            g(v)
def tail_with(xs, d):
    # FALLBACK code object 14; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 116; 102 code bytes
    # 000000  LOAD_FAST 0 (xs) | 000002  GET_ITER | 000004  FOR_ITER 92 (to 98) | 000006  STORE_FAST 2 (x) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (d) | 000012  LOAD_FAST 2 (x) | 000014  BINARY_SUBSCR | 000016  STORE_FAST 3 (v) | 000018  POP_BLOCK | 000020  JUMP_FORWARD 22 (to 44) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (KeyError) | 000026  JUMP_IF_NOT_EXC_MATCH 42 (to 42) | 000028  POP_TOP | 000030  POP_TOP | 000032  POP_TOP | 000034  LOAD_CONST 0 (None) | 000036  STORE_FAST 3 (v) | 000038  POP_EXCEPT | 000040  JUMP_FORWARD 2 (to 44) | 000042  RERAISE | 000044  LOAD_FAST 3 (v) | 000046  POP_JUMP_IF_FALSE 4 (to 4) | 000048  LOAD_GLOBAL 1 (G) | 000050  LOAD_FAST 3 (v) | 000052  CALL_FUNCTION 1 | 000054  SETUP_WITH 24 (to 80) | 000056  POP_TOP | 000058  LOAD_GLOBAL 2 (g) | 000060  LOAD_FAST 3 (v) | 000062  CALL_FUNCTION 1 | 000064  POP_TOP | 000066  POP_BLOCK | 000068  LOAD_CONST 0 (None) | 000070  DUP_TOP | 000072  DUP_TOP | 000074  CALL_FUNCTION 3 | 000076  POP_TOP | 000078  JUMP_ABSOLUTE 4 (to 4) | 000080  WITH_EXCEPT_START | 000082  POP_JUMP_IF_TRUE 86 (to 86) | 000084  RERAISE | 000086  POP_TOP | 000088  POP_TOP | 000090  POP_TOP | 000092  POP_EXCEPT | 000094  POP_TOP | 000096  JUMP_ABSOLUTE 4 (to 4) | 000098  LOAD_CONST 0 (None) | 000100  RETURN_VALUE | 
def tail_finally_arm(xs, d):
    # FALLBACK code object 15; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 126; 86 code bytes
    # 000000  LOAD_FAST 0 (xs) | 000002  GET_ITER | 000004  FOR_ITER 76 (to 82) | 000006  STORE_FAST 2 (x) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (d) | 000012  LOAD_FAST 2 (x) | 000014  BINARY_SUBSCR | 000016  STORE_FAST 3 (v) | 000018  POP_BLOCK | 000020  JUMP_FORWARD 22 (to 44) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (KeyError) | 000026  JUMP_IF_NOT_EXC_MATCH 42 (to 42) | 000028  POP_TOP | 000030  POP_TOP | 000032  POP_TOP | 000034  LOAD_CONST 0 (None) | 000036  STORE_FAST 3 (v) | 000038  POP_EXCEPT | 000040  JUMP_FORWARD 2 (to 44) | 000042  RERAISE | 000044  LOAD_FAST 3 (v) | 000046  POP_JUMP_IF_FALSE 4 (to 4) | 000048  SETUP_FINALLY 20 (to 70) | 000050  LOAD_GLOBAL 1 (g) | 000052  LOAD_FAST 3 (v) | 000054  CALL_FUNCTION 1 | 000056  POP_TOP | 000058  POP_BLOCK | 000060  LOAD_GLOBAL 2 (h) | 000062  LOAD_FAST 3 (v) | 000064  CALL_FUNCTION 1 | 000066  POP_TOP | 000068  JUMP_ABSOLUTE 4 (to 4) | 000070  LOAD_GLOBAL 2 (h) | 000072  LOAD_FAST 3 (v) | 000074  CALL_FUNCTION 1 | 000076  POP_TOP | 000078  RERAISE | 000080  JUMP_ABSOLUTE 4 (to 4) | 000082  LOAD_CONST 0 (None) | 000084  RETURN_VALUE | 
