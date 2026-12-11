# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K94 fixture: 3.14 borrowed loads after try suites (compile only).'
class Node:
    def describe(self, label):
        try:
            name = self.name
        except AttributeError:
            return '<%s>' % label
        else:
            return f'''<{label!s} name={name!r}>'''
    def width(self, size):
        try:
            text = self.text
        except AttributeError:
            return None
        else:
            return f'''{text!r:>10} {size!s}'''
    def check(self, *, strict=True):
        if strict:
            return self.verify(self)
        try:
            return self.probe(self.stat(strict=strict).mode)
        except OSError, ValueError:
            return False
    def tail(self, items, count):
        try:
            items = items[count:]
        except TypeError:
            raise ValueError(count)
        else:
            return items
    def walk(self, parts, sep):
        try:
            for part in parts:
                sep = part.strip(sep)
        except AttributeError:
            raise
        else:
            return sep
    def lookup(self, key):
        try:
            return super().lookup(key)
        except KeyError:
            return None
def exists(path, fd):
    if fd is None:
        return path.exists()
    try:
        path.stat(fd=fd)
    except OSError:
        return False
    else:
        return True
def spawn(command, runner, env):
    try:
        found = runner.which(command)
        if found is None:
            return None
        proc = runner.start(found, stdout=runner.PIPE, env=env)
        return proc.wait()
    except OSError:
        return None
def spawn_lines(command, runner, env):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # 3.14 borrowed-load flags disagree with the recovered statement layout (offset 50)
    ...
    # CPython 3.14, first line 75; 178 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 1 (runner)
    # 000006  LOAD_ATTR 1 (which + NULL|self)
    # 000026  LOAD_FAST_BORROW 0 (command)
    # 000028  CALL 1
    # 000036  STORE_FAST 3 (found)
    # 000038  LOAD_FAST_BORROW 3 (found)
    # 000040  POP_JUMP_IF_NOT_NONE 3 (to 50)
    # 000044  NOT_TAKEN
    # 000046  LOAD_CONST 0 (None)
    # 000048  RETURN_VALUE
    # 000050  LOAD_FAST_BORROW 1 (runner)
    # 000052  LOAD_ATTR 3 (start + NULL|self)
    # 000072  LOAD_FAST_BORROW 3 (found)
    # 000074  LOAD_FAST_BORROW 1 (runner)
    # 000076  LOAD_ATTR 4 (PIPE)
    # 000096  LOAD_FAST_BORROW 2 (env)
    # 000098  LOAD_CONST 1 (<marshal kind 14, count 2>)
    # 000100  CALL_KW 3
    # 000108  STORE_FAST 4 (proc)
    # 000110  LOAD_FAST_BORROW 4 (proc)
    # 000112  LOAD_ATTR 7 (wait + NULL|self)
    # 000132  CALL 0
    # 000140  RETURN_VALUE
    # 000142  PUSH_EXC_INFO
    # 000144  LOAD_GLOBAL 8 (OSError)
    # 000154  CHECK_EXC_MATCH
    # 000156  POP_JUMP_IF_FALSE 5 (to 170)
    # 000160  NOT_TAKEN
    # 000162  POP_TOP
    # 000164  POP_EXCEPT
    # 000166  LOAD_CONST 0 (None)
    # 000168  RETURN_VALUE
    # 000170  RERAISE 0
    # 000172  COPY 3
    # 000174  POP_EXCEPT
    # 000176  RERAISE 1
    # exception table: 22 encoded bytes (validated)
    # exception bytes +0: 82 15 41 07 00 99 2d 41 07 00 c1 07 0b 41 16 03
    # exception bytes +16: c1 15 01 41 16 03
