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
    # CPython 3.8, first line 116; 84 code bytes
    # 000000  LOAD_FAST 0 (xs) | 000002  GET_ITER | 000004  FOR_ITER 74 (to 80) | 000006  STORE_FAST 2 (x) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (d) | 000012  LOAD_FAST 2 (x) | 000014  BINARY_SUBSCR | 000016  STORE_FAST 3 (v) | 000018  POP_BLOCK | 000020  JUMP_FORWARD 24 (to 46) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (KeyError) | 000026  COMPARE_OP 10 (exception match) | 000028  POP_JUMP_IF_FALSE 44 (to 44) | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_TOP | 000036  LOAD_CONST 0 (None) | 000038  STORE_FAST 3 (v) | 000040  POP_EXCEPT | 000042  JUMP_FORWARD 2 (to 46) | 000044  END_FINALLY | 000046  LOAD_FAST 3 (v) | 000048  POP_JUMP_IF_FALSE 4 (to 4) | 000050  LOAD_GLOBAL 1 (G) | 000052  LOAD_FAST 3 (v) | 000054  CALL_FUNCTION 1 | 000056  SETUP_WITH 14 (to 72) | 000058  POP_TOP | 000060  LOAD_GLOBAL 2 (g) | 000062  LOAD_FAST 3 (v) | 000064  CALL_FUNCTION 1 | 000066  POP_TOP | 000068  POP_BLOCK | 000070  BEGIN_FINALLY | 000072  WITH_CLEANUP_START | 000074  WITH_CLEANUP_FINISH | 000076  END_FINALLY | 000078  JUMP_ABSOLUTE 4 (to 4) | 000080  LOAD_CONST 0 (None) | 000082  RETURN_VALUE | 
def tail_finally_arm(xs, d):
    # FALLBACK code object 15; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.8, first line 126; 80 code bytes
    # 000000  LOAD_FAST 0 (xs) | 000002  GET_ITER | 000004  FOR_ITER 70 (to 76) | 000006  STORE_FAST 2 (x) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (d) | 000012  LOAD_FAST 2 (x) | 000014  BINARY_SUBSCR | 000016  STORE_FAST 3 (v) | 000018  POP_BLOCK | 000020  JUMP_FORWARD 24 (to 46) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (KeyError) | 000026  COMPARE_OP 10 (exception match) | 000028  POP_JUMP_IF_FALSE 44 (to 44) | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_TOP | 000036  LOAD_CONST 0 (None) | 000038  STORE_FAST 3 (v) | 000040  POP_EXCEPT | 000042  JUMP_FORWARD 2 (to 46) | 000044  END_FINALLY | 000046  LOAD_FAST 3 (v) | 000048  POP_JUMP_IF_FALSE 4 (to 4) | 000050  SETUP_FINALLY 12 (to 64) | 000052  LOAD_GLOBAL 2 (g) | 000054  LOAD_FAST 3 (v) | 000056  CALL_FUNCTION 1 | 000058  POP_TOP | 000060  POP_BLOCK | 000062  BEGIN_FINALLY | 000064  LOAD_GLOBAL 1 (h) | 000066  LOAD_FAST 3 (v) | 000068  CALL_FUNCTION 1 | 000070  POP_TOP | 000072  END_FINALLY | 000074  JUMP_ABSOLUTE 4 (to 4) | 000076  LOAD_CONST 0 (None) | 000078  RETURN_VALUE | 
