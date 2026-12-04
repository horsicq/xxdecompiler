# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only CPython oracle. Never imports or executes the supplied input.

No constant reordering is permitted. Creation sites are compared as parent
instructions and constant slots, including unused slots. Run with matching
CPython 2.7 or 3.6-3.14; settings are explicit, never guessed from code.
"""
import argparse
import bisect
import binascii
import collections
import dis
import io
import json
import marshal
import platform
import struct
import sys
import types

PY2 = sys.version_info[0] == 2
if PY2:
    import imp
    MAGIC_NUMBER = imp.get_magic()
    INTEGER_TYPES = (int, long)
    TEXT_TYPES = (str, unicode)
    RecursionError = RuntimeError
else:
    import importlib.util
    MAGIC_NUMBER = importlib.util.MAGIC_NUMBER
    INTEGER_TYPES = (int,)
    TEXT_TYPES = (str,)
SCALAR_TYPES = (type(None), bool, bytes, type(Ellipsis)) + INTEGER_TYPES + TEXT_TYPES
_Instruction27 = collections.namedtuple("Instruction27", "opname opcode arg argval offset")


def compile_source(data, filename, mode="exec", flags=0, optimize=0):
    """Compile only; 2.7 optimization is fixed when the interpreter starts."""
    if PY2:
        if optimize != sys.flags.optimize:
            raise InvalidCode("2.7 --optimize must match interpreter -O/-OO")
        return compile(data, filename, mode, flags=flags, dont_inherit=True)
    return compile(data, filename, mode, flags=flags, dont_inherit=True, optimize=optimize)

MAX_BYTES = 64 * 1024 * 1024
MAX_NODES = 1000000
MAX_DEPTH = 100
IGNORED = ["co_filename", "co_firstlineno", "co_lnotab", "co_linetable",
           "co_positions (line and position tables)",
           "3.13 compiler class __firstlineno__ equal to co_firstlineno (exclusive proven prologue use)"]
FIELDS = ("co_argcount", "co_posonlyargcount", "co_kwonlyargcount", "co_flags",
          "co_name", "co_qualname", "co_varnames", "co_cellvars", "co_freevars",
          "co_names", "co_nlocals", "co_stacksize")


def fingerprint():
    return {"implementation": platform.python_implementation().lower(), "release": sys.version.split()[0],
            "build": sys.version, "magic": binascii.hexlify(MAGIC_NUMBER).decode("ascii"),
            "executable": sys.executable}


def load_pyc(path):
    with open(path, "rb") as stream:
        data = stream.read(MAX_BYTES + 1)
    header = 8 if PY2 else 12 if sys.version_info[:2] < (3, 7) else 16
    if len(data) > MAX_BYTES or len(data) <= header:
        raise ValueError("pyc size outside limits")
    if data[:4] != MAGIC_NUMBER:
        raise ValueError("magic does not match this interpreter")
    flags = struct.unpack("<I", data[4:8])[0] if header == 16 else 0
    if flags not in (0, 1, 3):
        raise ValueError("invalid pyc header flags")
    # Python 2.7 marshal.load requires a real file, not BytesIO. Keep its file
    # position so trailing marshal data is rejected on every release.
    with open(path, "rb") as stream:
        if stream.read(header) != data[:header]:
            raise ValueError("pyc changed while reading")
        code = marshal.load(stream)
        if type(code) is not types.CodeType or stream.read(1):
            raise ValueError("expected one module code object and no trailing data")
    return code


class InvalidCode(ValueError):
    pass


def py27_instructions(data):
    """Bounded 1/3-byte decoding; EXTENDED_ARG adds sixteen operand bits.

    No input bytecode is executed. Argument bytes are never jump boundaries.
    The CPython 2.7 evaluation loop uses a 32-bit instruction argument.
    """
    offset, extended, prefix = 0, 0, False
    while offset < len(data):
        start = offset
        op = ord(data[offset])
        offset += 1
        name = dis.opname[op]
        if name.startswith("<"):
            raise InvalidCode("unknown opcode")
        arg = None
        if op >= dis.HAVE_ARGUMENT:
            if len(data) - offset < 2:
                raise InvalidCode("truncated instruction operand")
            arg = extended | ord(data[offset]) | (ord(data[offset + 1]) << 8)
            offset += 2
        elif prefix:
            raise InvalidCode("EXTENDED_ARG before argumentless instruction")
        if op == dis.EXTENDED_ARG:
            if prefix:
                raise InvalidCode("2.7 instruction argument exceeds 32 bits")
            extended, prefix = arg << 16, True
        else:
            extended, prefix = 0, False
        value = offset + arg if op in dis.hasjrel else arg
        yield _Instruction27(name, op, arg, value, start)
    if prefix:
        raise InvalidCode("trailing EXTENDED_ARG")


def split_instruction(item):
    shapes = {"LOAD_FAST_BORROW_LOAD_FAST_BORROW": ("LOAD_FAST_BORROW", "LOAD_FAST_BORROW"),
              "LOAD_FAST_LOAD_FAST": ("LOAD_FAST", "LOAD_FAST"),
              "STORE_FAST_LOAD_FAST": ("STORE_FAST", "LOAD_FAST"),
              "STORE_FAST_STORE_FAST": ("STORE_FAST", "STORE_FAST")}
    names = shapes.get(item.opname)
    if names is None:
        return [item]
    return [item._replace(opname=name, opcode=dis.opmap[name], arg=arg)
            for name, arg in zip(names, (item.arg >> 4, item.arg & 15))]


def comparison_shape(code):
    instructions, exceptions = canonical(code)
    constants = list(enumerate(code.co_consts))
    if sys.version_info[:2] not in ((3, 13), (3, 14)) or code.co_flags & 1:
        return instructions, exceptions, constants
    raw = list(dis.get_instructions(code))
    raw = [item for item in raw if item.opname not in ("EXTENDED_ARG", "CACHE", "RESUME", "MAKE_CELL", "COPY_FREE_VARS")]
    # Only the exact compiler class prologue qualifies. A user assignment or
    # a changed integer fails this proof and is compared without relaxation.
    if len(raw) < 6 or [(i.opname, i.argval) for i in raw[:2]] != [("LOAD_NAME", "__name__"), ("STORE_NAME", "__module__")]:
        return instructions, exceptions, constants
    if raw[2].opname != "LOAD_CONST" or raw[2].argval != getattr(code, "co_qualname", code.co_name) or raw[3].opname != "STORE_NAME" or raw[3].argval != "__qualname__":
        return instructions, exceptions, constants
    line, store = raw[4:6]
    if line.opname not in ("LOAD_CONST", "LOAD_SMALL_INT") or type(line.argval) is not int or line.argval != code.co_firstlineno or store.opname != "STORE_NAME" or store.argval != "__firstlineno__":
        return instructions, exceptions, constants
    logical = [part for item in dis.get_instructions(code) if item.opname not in ("EXTENDED_ARG", "CACHE")
               for part in split_instruction(item)]
    position = next(i for i, item in enumerate(logical) if item.offset == line.offset)
    uses = [i for i, item in enumerate(logical) if item.opcode in dis.hasconst and item.arg == line.arg]
    if line.opname == "LOAD_CONST" and uses != [position]:
        return instructions, exceptions, list(enumerate(code.co_consts))
    constants = [(index, value) for index, value in constants if line.opname != "LOAD_CONST" or index != line.arg]
    slots = {old: new for new, (old, _) in enumerate(constants)}
    normalized = []
    for index, ((name, operand), item) in enumerate(zip(instructions, logical)):
        if index == position:
            operand = "compiler class first line"
        elif item.opcode in dis.hasconst:
            operand = slots[item.arg]
        if index == position and sys.version_info[:2] == (3, 14):
            name = "compiler class first line"
        normalized.append((name, operand))
    return normalized, exceptions, constants


def branches(code):
    """3.14 branch iterator offsets normalized through the same logical units."""
    if not hasattr(code, "co_branches"):
        return ()
    aliases, prefixes, index = {}, [], 0
    for item in dis.get_instructions(code):
        if item.opname == "CACHE":
            continue
        if item.opname == "EXTENDED_ARG":
            prefixes.append(item.offset)
            continue
        for offset in prefixes + [item.offset]:
            aliases[offset] = index
        prefixes = []
        index += len(split_instruction(item))
    aliases[len(code.co_code)] = index
    result = []
    for row in code.co_branches():
        if len(result) >= MAX_NODES or len(row) != 3 or any(type(x) is not int or x not in aliases for x in row):
            raise InvalidCode("invalid branch iterator boundary")
        result.append(tuple(aliases[x] for x in row))
    return tuple(result)

def validate_positions(code):
    """Positions are not equal across source layouts; their encoding must be complete."""
    count = 0
    for line, end, column, end_column in code.co_positions():
        count += 1
        if count > MAX_NODES:
            raise InvalidCode("position work limit")
        if line is None:
            if any(x is not None for x in (end, column, end_column)):
                raise InvalidCode("inconsistent absent position")
        elif type(line) is not int or line < 0 or type(end) is not int or end < line:
            raise InvalidCode("invalid position line range")
        elif (column is None) != (end_column is None) or (column is not None and
                (type(column) is not int or type(end_column) is not int or column < 0 or end_column < 0
                 or (line == end and end_column < column))):
            raise InvalidCode("invalid position column range")
    if count != len(code.co_code) // 2:
        raise InvalidCode("position table does not cover wordcode")


def canonical(code):
    """Keep full numeric operands, except byte jump offsets become indexes.

    EXTENDED_ARG prefixes alias the following instruction. Cache boundaries
    map to the next instruction for exclusive exception ends only. Targets
    must start a logical instruction (including its EXTENDED_ARG prefix).
    """
    if (not PY2 and len(code.co_code) % 2) or len(code.co_code) > (3 if PY2 else 2) * MAX_NODES:
        raise InvalidCode("instruction size/work limit")
    if sys.version_info[:2] == (3, 14):
        validate_positions(code)
    raw = py27_instructions(code.co_code) if PY2 else dis.get_instructions(code)
    instructions, starts, aliases = [], [], {}
    prefixes = []
    tables = ()
    if PY2:
        if max(len(code.co_consts), len(code.co_names), len(code.co_varnames),
               len(code.co_cellvars) + len(code.co_freevars)) > MAX_NODES:
            raise InvalidCode("instruction table size limit")
        tables = ((dis.hasconst, code.co_consts), (dis.hasname, code.co_names),
                  (dis.haslocal, code.co_varnames),
                  (dis.hasfree, code.co_cellvars + code.co_freevars),
                  (dis.hascompare, dis.cmp_op))
    for item in raw:
        if item.opname == "CACHE":
            continue
        if item.opname == "EXTENDED_ARG":
            prefixes.append(item.offset)
            continue
        if item.opname.startswith("<"):
            raise InvalidCode("unknown opcode")
        for opcodes, values in tables:
            if item.opcode in opcodes and not 0 <= item.arg < len(values):
                raise InvalidCode("instruction operand outside table")
        index = len(instructions)
        # Entering after a 2.7 EXTENDED_ARG would lose its high operand bits.
        # Only the first prefix is a valid entry to that logical instruction.
        for offset in (prefixes[:1] if PY2 and prefixes else prefixes + [item.offset]):
            aliases[offset] = index
        expanded = split_instruction(item)
        starts.extend([prefixes[0] if prefixes else item.offset] * len(expanded))
        prefixes = []
        instructions.extend(expanded)
        if len(instructions) > MAX_NODES:
            raise InvalidCode("expanded instruction work limit")
    if prefixes:
        raise InvalidCode("trailing EXTENDED_ARG")
    aliases[len(code.co_code)] = len(instructions)

    def target(offset, end=False):
        if PY2 and not end and offset == len(code.co_code):
            raise InvalidCode("jump target is past the last instruction")
        if offset in aliases:
            return aliases[offset]
        if end and 0 <= offset <= len(code.co_code):
            return bisect.bisect_left(starts, offset)
        raise InvalidCode("target outside instruction boundaries: %s" % offset)

    result = []
    for item in instructions:
        operand = item.arg
        if item.opcode in dis.hasjabs or item.opcode in dis.hasjrel:
            operand = target(item.argval)
        result.append((item.opname, operand))
    exceptions = []
    if hasattr(code, "co_exceptiontable"):
        # Validate full variable-length integer consumption before dis parses it.
        table = code.co_exceptiontable
        pos = 0
        while pos < len(table):
            for _ in range(4):
                while True:
                    if pos >= len(table):
                        raise InvalidCode("truncated exception table")
                    byte = table[pos]
                    pos += 1
                    if not byte & 64:
                        break
        for entry in dis.Bytecode(code).exception_entries:
            if len(exceptions) >= MAX_NODES:
                raise InvalidCode("exception entry work limit")
            if entry.start >= entry.end or entry.end > len(code.co_code):
                raise InvalidCode("invalid exception range")
            exceptions.append((target(entry.start), target(entry.end, True),
                               target(entry.target), entry.depth, entry.lasti))
    return result, exceptions




class Comparator:
    def __init__(self, outcomes=None):
        self.nodes = 0
        self.active = set()
        self.objects = []
        self.key_budget = [MAX_NODES]
        self.outcomes = outcomes

    def constant(self, a, b, path, depth):
        self.nodes += 1
        if self.nodes > MAX_NODES or depth > MAX_DEPTH:
            raise InvalidCode("comparison work/depth limit")
        if type(a) is not type(b):
            return path + ": constant types differ (%s / %s)" % (type(a).__name__, type(b).__name__)
        if type(a) is types.CodeType:
            name = getattr(a, "co_qualname", a.co_name)
            return self.code(a, b, path + " -> " + name, depth + 1)
        if type(a) is float:
            return None if struct.pack("!d", a) == struct.pack("!d", b) else path + ": float bits differ"
        if type(a) is complex:
            return (self.constant(a.real, b.real, path + ".real", depth + 1) or
                    self.constant(a.imag, b.imag, path + ".imag", depth + 1))
        if type(a) in (tuple, frozenset, slice):
            pair = (id(a), id(b))
            if pair in self.active:
                raise InvalidCode("cyclic constant graph")
            self.active.add(pair)
            try:
                if type(a) is slice:
                    left, right = (a.start, a.stop, a.step), (b.start, b.stop, b.step)
                elif type(a) is frozenset:
                    # A bit/type-strict total key avoids Python's True == 1,
                    # signed-zero and NaN equality, also inside unordered sets.
                    if len(a) > MAX_NODES or len(b) > MAX_NODES:
                        raise InvalidCode("unordered constant size limit")
                    left = sorted(a, key=lambda x: constant_key(x, budget=self.key_budget))
                    right = sorted(b, key=lambda x: constant_key(x, budget=self.key_budget))
                else:
                    left, right = a, b
                if len(left) != len(right):
                    return path + ": constant length differs"
                for index, (x, y) in enumerate(zip(left, right)):
                    error = self.constant(x, y, path + "[%d]" % index, depth + 1)
                    if error:
                        return error
                return None
            finally:
                self.active.remove(pair)
        if type(a) not in SCALAR_TYPES:
            raise InvalidCode("unsupported constant kind: " + type(a).__name__)
        return None if a == b else path + ": values differ"

    def detached(self, a, b, path, depth):
        """Verify detached structured children of an opaque body.

        A child that is structured on its own is printed inside the opaque
        body as a detached definition. The body is opaque, so the child cannot
        be matched through a creation site or a constant slot; the qualified
        name (itself compared strictly below) is the only link. Anything the
        parent owns - defaults, annotations, decorators, bases, the parent
        instructions - stays out of scope and receives no credit. A mismatch
        revokes verification just as it does for an ordinary structured child.
        Printed opaque children are traversed too, to find detached descendants
        without granting their enclosing bodies any verification credit.
        """
        self.nodes += 1
        if depth > MAX_DEPTH or self.nodes > MAX_NODES:
            raise InvalidCode("detached comparison work/depth limit")
        children = []
        for index, value in enumerate(a.co_consts):
            if type(value) is not types.CodeType:
                continue
            child_path = path + ": co_consts[%d] -> " % index + getattr(value, "co_qualname", value.co_name)
            outcome = self.outcomes.get(child_path)
            if outcome is None:
                raise InvalidCode("missing code-object outcome: " + child_path)
            children.append((getattr(value, "co_qualname", value.co_name), value, child_path, outcome))
        if not children:
            return None
        pool = {}
        for value in b.co_consts:
            if type(value) is types.CodeType:
                pool.setdefault(getattr(value, "co_qualname", value.co_name), []).append(value)
        first_error = None
        for qualname, original_child, child_path, outcome in children:
            candidates = pool.get(qualname)
            if not candidates:
                if outcome == "structured":
                    error = child_path + ": detached definition is absent from the opaque body"
                    first_error = first_error or error
                    self.objects.append({"path": child_path, "status": "mismatch", "reason": error})
                continue
            candidate = candidates.pop(0)
            if outcome == "structured":
                error = self.code(original_child, candidate, child_path, depth + 1)
            else:
                # This definition's creation site is opaque too. Only look for
                # independently structured descendants; its interface has no
                # recovered parent proof and receives no credit.
                self.objects.append({"path": child_path, "status": "fallback", "reason": "opaque enclosing definition"})
                error = self.detached(original_child, candidate, child_path, depth + 1)
            first_error = first_error or error
        return first_error

    def code(self, a, b, path="<module>", depth=0):
        if depth > MAX_DEPTH:
            raise InvalidCode("code depth limit")
        row = {"path": path, "status": "verified", "reason": None}
        self.objects.append(row)
        error = None
        if self.outcomes is not None and self.outcomes.get(path) != "structured":
            # Substitute the original code constant at this exact creation
            # slot after checking the compiler-visible interface. No parent
            # instruction, constant slot or sibling is relaxed. Descendants
            # of this opaque body cannot receive verification credit.
            if path not in self.outcomes:
                raise InvalidCode("missing code-object outcome: " + path)
            interface = ("co_argcount", "co_posonlyargcount", "co_kwonlyargcount",
                         "co_name", "co_qualname", "co_freevars")
            for field in interface:
                if hasattr(a, field) and getattr(a, field) != getattr(b, field):
                    error = error or path + ": fallback interface " + field + " differs"
            parameters = a.co_argcount + getattr(a, "co_kwonlyargcount", 0) + bool(a.co_flags & 4) + bool(a.co_flags & 8)
            if a.co_varnames[:parameters] != b.co_varnames[:parameters]:
                error = error or path + ": fallback parameter names differ"
            if (a.co_flags & ~0x40) != (b.co_flags & ~0x40):
                error = error or path + ": fallback flags differ"
            error = error or self.detached(a, b, path, depth)
            row.update(status="mismatch" if error else "fallback", reason=error or "opaque body; creation site checked by parent")
            return error
        for field in FIELDS:
            if hasattr(a, field) and getattr(a, field) != getattr(b, field):
                error = error or path + ": " + field + " differs"
        ai, ae, ac = comparison_shape(a)
        bi, be, bc = comparison_shape(b)
        if ai != bi:
            index = next((i for i, pair in enumerate(zip(ai, bi)) if pair[0] != pair[1]), min(len(ai), len(bi)))
            error = error or path + ": instructions[%d] differ" % index
        if ae != be:
            error = error or path + ": exception table differs"
        if branches(a) != branches(b):
            error = error or path + ": branch table differs"
        if len(ac) != len(bc):
            error = error or path + ": co_consts length differs"
        # Visit all children even after a parent difference, for object counts.
        for (index, x), (_, y) in zip(ac, bc):
            difference = self.constant(x, y, path + ": co_consts[%d]" % index, depth + 1)
            error = error or difference
        row.update(status="mismatch" if error else "verified", reason=error)
        return error


def constant_key(value, depth=0, budget=None):
    if budget is None:
        budget = [MAX_NODES]
    budget[0] -= 1
    if depth > MAX_DEPTH or budget[0] < 0:
        raise InvalidCode("constant key depth limit")
    kind = type(value).__name__
    if type(value) is types.CodeType:
        instructions, exceptions = canonical(value)
        return kind, (tuple((field, constant_key(getattr(value, field), depth + 1, budget))
                            for field in FIELDS if hasattr(value, field)),
                      tuple((name, -1 if arg is None else arg) for name, arg in instructions),
                      tuple(exceptions), tuple(constant_key(x, depth + 1, budget) for x in value.co_consts))
    if type(value) is float:
        return kind, binascii.hexlify(struct.pack("!d", value)).decode("ascii")
    if type(value) is complex:
        return kind, (constant_key(value.real, depth + 1, budget), constant_key(value.imag, depth + 1, budget))
    if type(value) in (tuple, frozenset):
        keys = [constant_key(item, depth + 1, budget) for item in value]
        return kind, tuple(sorted(keys) if type(value) is frozenset else keys)
    if type(value) is slice:
        return kind, tuple(constant_key(x, depth + 1, budget) for x in (value.start, value.stop, value.step))
    if type(value) in INTEGER_TYPES:
        # Hex formatting is bounded by the integer bit length, independent of
        # Python 3.11's decimal-string limit and Python 2's trailing L in hex().
        return kind, (value < 0, "%x" % abs(value))
    if type(value) in SCALAR_TYPES:
        return kind, repr(value)
    raise InvalidCode("unsupported unordered constant kind")


def compare_objects(original, candidate, outcomes=None):
    comparator = Comparator(outcomes)
    reason = comparator.code(original, candidate)
    if outcomes is not None:
        known = {row["path"] for row in comparator.objects}
        for path, outcome in outcomes.items():
            if path not in known:
                if outcome == "structured":
                    reason = reason or path + ": structured object hidden inside opaque body"
                comparator.objects.append({"path": path, "status": "fallback", "reason": "enclosing opaque body"})
        if reason:
            for row in comparator.objects:
                if row["status"] == "verified":
                    row.update(status="mismatch", reason="partial module comparison failed: " + reason)
    partial = outcomes is not None and any(value != "structured" for value in outcomes.values())
    return {"status": "mismatch" if reason else "incomplete" if partial else "verified", "reason": reason,
            "ignored": IGNORED, "code_objects": comparator.objects}


def comparison_outcomes(code, unit):
    """Map native unique marshal order to exact constant-slot paths.

    Normal compiler code constants form a tree. Refuse shared/container code
    here rather than matching ambiguous names or granting incomplete credit.
    """
    rows, seen = [], set()
    def visit(value, path, depth):
        if depth > MAX_DEPTH or len(rows) >= 100000 or id(value) in seen:
            raise InvalidCode("ambiguous/oversized partial code tree")
        seen.add(id(value))
        rows.append(path)
        for index, child in enumerate(value.co_consts):
            if type(child) is types.CodeType:
                visit(child, path + ": co_consts[%d] -> " % index + getattr(child, "co_qualname", child.co_name), depth + 1)
            elif type(child) in (tuple, frozenset) and any(type(item) is types.CodeType for item in child):
                raise InvalidCode("container code constants unsupported in partial verification")
    visit(code, "<module>", 0)
    if type(unit) is not dict or type(unit.get("code_objects")) is not list or type(unit.get("structured")) not in INTEGER_TYPES:
        raise InvalidCode("invalid partial report fields")
    entries = unit["code_objects"]
    if len(rows) != len(entries):
        raise InvalidCode("partial report code-object count differs")
    result = {}
    for path, entry in zip(rows, entries):
        if type(entry) is not dict or type(entry.get("outcome")) not in TEXT_TYPES:
            raise InvalidCode("invalid partial code-object entry")
        outcome = entry["outcome"]
        if outcome not in ("structured", "fallback", "failed"):
            raise InvalidCode("unknown partial outcome")
        result[path] = outcome
    if sum(value == "structured" for value in result.values()) != unit["structured"]:
        raise InvalidCode("partial structured count differs")
    if "complete" in unit and (type(unit["complete"]) is not bool or unit["complete"] != all(value == "structured" for value in result.values())):
        raise InvalidCode("partial completeness flag differs")
    return result


def compare_paths(original, source, optimize=0, flags=0, mode="exec", unit=None):
    settings = {"optimize": optimize, "flags": flags, "mode": mode, "dont_inherit": True}
    common = {"settings": settings, "interpreter": fingerprint(), "ignored": IGNORED}
    if PY2 and optimize != sys.flags.optimize:
        return dict(common, status="invalid_input", reason="2.7 --optimize must match interpreter -O/-OO")
    try:
        code = load_pyc(original)
        with open(source, "rb") as stream:
            data = stream.read(MAX_BYTES + 1)
        if len(data) > MAX_BYTES:
            raise ValueError("source size limit")
    except (IOError, OSError, ValueError, EOFError, TypeError, MemoryError, RecursionError, SystemError) as exc:
        return dict(common, status="invalid_input", reason=str(exc))
    try:
        candidate = compile_source(data, "<comparison>", mode, flags, optimize)
    except (SyntaxError, ValueError, TypeError, OverflowError, MemoryError, RecursionError, SystemError) as exc:
        return dict(common, status="does_not_compile", reason=str(exc))
    if type(candidate) is not types.CodeType:
        return dict(common, status="invalid_input", reason="compiler flags did not produce a code object")
    try:
        result = compare_objects(code, candidate, comparison_outcomes(code, unit) if unit is not None else None)
    except (ValueError, TypeError, IndexError, KeyError, OverflowError, MemoryError, RecursionError, SystemError) as exc:
        result = {"status": "invalid_input", "reason": str(exc), "ignored": IGNORED}
    result.update(common)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--original", required=True)
    parser.add_argument("--source", required=True)
    parser.add_argument("--optimize", type=int, choices=(0, 1, 2), default=0)
    parser.add_argument("--flags", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--mode", choices=("exec", "eval", "single"), default="exec")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--unit-report", help="explicit partial-module outcomes JSON; opaque bodies receive no verification credit")
    args = parser.parse_args()
    if platform.python_implementation() != "CPython" or not (sys.version_info[:2] == (2, 7) or (3, 6) <= sys.version_info[:2] <= (3, 14)):
        result = {"status": "invalid_input", "reason": "requires CPython 2.7 or 3.6-3.14"}
    else:
        unit = None
        if args.unit_report:
            try:
                with io.open(args.unit_report, encoding="utf-8") as stream:
                    content = stream.read(MAX_BYTES + 1)
                if len(content) > MAX_BYTES:
                    raise InvalidCode("partial report size limit")
                unit = json.loads(content)
            except (IOError, OSError, ValueError, MemoryError, RecursionError) as exc:
                result = {"status": "invalid_input", "reason": str(exc), "ignored": IGNORED}
            else:
                result = compare_paths(args.original, args.source, args.optimize, args.flags, args.mode, unit)
        else:
            result = compare_paths(args.original, args.source, args.optimize, args.flags, args.mode)
    print(json.dumps(result, sort_keys=True) if args.json else
          result["status"] + (": " + result["reason"] if result.get("reason") else "") +
          "\nIgnored: " + ", ".join(IGNORED))
    return 0 if result["status"] in ("verified", "incomplete") else 1


if __name__ == "__main__":
    sys.exit(main())
