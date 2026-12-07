# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Deterministic, seeded generator of damaged pyc files (data only).

The generator reads seed pyc files (written by damaged_seed_builder.py from our
own fixtures, or a sample of compiled stdlib pycs) as bytes, walks their marshal
stream with its own byte-level walker, and writes damaged variants plus a JSON
manifest. It never loads a seed or a variant with marshal, never imports or runs
anything it reads or writes. The same seeds and the same --seed always produce
byte-identical files and manifest.

Mutation classes (see CLASSES): truncation at every marshal boundary, changed
bytes, header magic/flags/size, swapped type codes, large/negative lengths and
counts, self and out-of-range references, deep nesting of tuples and code
objects, damaged bytecode (unknown opcodes, odd lengths, bad jump targets, long
EXTENDED_ARG chains, stack-depth changes), co_stacksize/co_nlocals and other
code-header values, line and exception tables, and constants replaced by every
marshal type.
"""
import argparse
import hashlib
import json
from pathlib import Path
import random
import struct
import sys

FLAG_REF = 0x80
SINGLETONS = b'0NFTS.'
CLASSES = ('truncate', 'bytes', 'header', 'typecode', 'length', 'reference', 'nesting', 'bytecode',
           'code_fields', 'tables', 'constants', 'names', 'control')
MAX_FILE = 8 << 20


class WalkError(Exception):
    pass


class Node:
    __slots__ = ('start', 'end', 'type', 'flag', 'ref', 'lenoff', 'lenwidth', 'count', 'payload', 'kids',
                 'fields', 'ints', 'target')

    def __init__(self, start):
        self.start = start
        self.end = start
        self.type = 0
        self.flag = False
        self.ref = None
        self.lenoff = None
        self.lenwidth = 0
        self.count = 0
        self.payload = None
        self.kids = []
        self.fields = {}
        self.ints = []
        self.target = None


def release_tuple(release):
    major, minor = release.split('.')
    return int(major), int(minor)


def code_layout(release):
    """Field layout of a marshalled code object: raw int32 fields and objects."""
    version = release_tuple(release)
    if version >= (3, 11):
        return (('i', 'argcount'), ('i', 'posonlyargcount'), ('i', 'kwonlyargcount'), ('i', 'stacksize'),
                ('i', 'flags'), ('o', 'code'), ('o', 'consts'), ('o', 'names'), ('o', 'localsplusnames'),
                ('o', 'localspluskinds'), ('o', 'filename'), ('o', 'name'), ('o', 'qualname'),
                ('i', 'firstlineno'), ('o', 'linetable'), ('o', 'exceptiontable'))
    head = (('i', 'argcount'),) + ((('i', 'posonlyargcount'),) if version >= (3, 8) else ()) + (
        ('i', 'kwonlyargcount'), ('i', 'nlocals'), ('i', 'stacksize'), ('i', 'flags'))
    return head + (('o', 'code'), ('o', 'consts'), ('o', 'names'), ('o', 'varnames'), ('o', 'freevars'),
                   ('o', 'cellvars'), ('o', 'filename'), ('o', 'name'), ('i', 'firstlineno'),
                   ('o', 'linetable' if version >= (3, 10) else 'lnotab'))


class Walker:
    """Byte-level marshal walker. Records every object's extent, type byte,
    length field and children. Reference indices follow CPython's reservation
    order (pre-order). Raises WalkError on anything a seed should not contain."""

    def __init__(self, data, release, max_nodes=400000):
        self.data = data
        self.release = release_tuple(release)
        self.layout = code_layout(release)
        self.refs = []
        self.nodes = []
        self.max_nodes = max_nodes

    def u8(self, at):
        if at >= len(self.data):
            raise WalkError('truncated')
        return self.data[at]

    def i32(self, at):
        if at + 4 > len(self.data):
            raise WalkError('truncated')
        return struct.unpack_from('<i', self.data, at)[0]

    def walk(self, at, depth=0):
        if depth > 1500 or len(self.nodes) > self.max_nodes:
            raise WalkError('seed too deep or too large')
        node = Node(at)
        self.nodes.append(node)
        raw = self.u8(at)
        node.type = raw & 0x7f
        node.flag = bool(raw & FLAG_REF)
        t = chr(node.type)
        p = at + 1
        reserve = t in '([{<>)c:'
        if node.flag and reserve:
            node.ref = len(self.refs)
            self.refs.append(node)
        if t in '0NFTS.':
            pass
        elif t == 'i':
            p += 4
        elif t == 'I':
            p += 8
        elif t == 'g':
            p += 8
        elif t == 'y':
            p += 16
        elif t == 'f':
            node.lenoff, node.lenwidth = p, 1
            p += 1 + self.u8(p)
        elif t == 'x':
            node.lenoff, node.lenwidth = p, 1
            p += 1 + self.u8(p)
            p += 1 + self.u8(p)
        elif t == 'l':
            n = self.i32(p)
            node.lenoff, node.lenwidth, node.count = p, 4, n
            p += 4 + 2 * abs(n)
        elif t in 'stuaA':
            n = self.i32(p)
            if n < 0:
                raise WalkError('negative length')
            node.lenoff, node.lenwidth, node.count = p, 4, n
            node.payload = (p + 4, p + 4 + n)
            p += 4 + n
        elif t in 'zZ':
            n = self.u8(p)
            node.lenoff, node.lenwidth, node.count = p, 1, n
            node.payload = (p + 1, p + 1 + n)
            p += 1 + n
        elif t == 'r':
            node.lenoff, node.lenwidth = p, 4
            node.target = self.i32(p)
            p += 4
        elif t in '([<>':
            n = self.i32(p)
            if n < 0 or n > 1 << 20:
                raise WalkError('bad count')
            node.lenoff, node.lenwidth, node.count = p, 4, n
            p += 4
            for _ in range(n):
                kid = self.walk(p, depth + 1)
                node.kids.append(kid)
                p = kid.end
        elif t == ')':
            n = self.u8(p)
            node.lenoff, node.lenwidth, node.count = p, 1, n
            p += 1
            for _ in range(n):
                kid = self.walk(p, depth + 1)
                node.kids.append(kid)
                p = kid.end
        elif t == ':':
            if self.release < (3, 14):
                raise WalkError('slice type requires Python 3.14')
            for _ in range(3):
                kid = self.walk(p, depth + 1)
                node.kids.append(kid)
                p = kid.end
        elif t == '{':
            while True:
                if self.u8(p) == ord('0'):
                    p += 1
                    break
                for _ in range(2):
                    kid = self.walk(p, depth + 1)
                    node.kids.append(kid)
                    p = kid.end
        elif t == 'c':
            for kind, name in self.layout:
                if kind == 'i':
                    node.ints.append((name, p))
                    self.i32(p)
                    p += 4
                else:
                    kid = self.walk(p, depth + 1)
                    node.kids.append(kid)
                    node.fields[name] = kid
                    p = kid.end
        else:
            raise WalkError('unknown type %r' % t)
        if p > len(self.data):
            raise WalkError('truncated')
        if node.flag and not reserve:
            node.ref = len(self.refs)
            self.refs.append(node)
        node.end = p
        return node


def walk(data, header, release):
    walker = Walker(data, release)
    root = walker.walk(header)
    if root.end != len(data) or chr(root.type) != 'c':
        raise WalkError('seed is not one code object')
    return walker, root


def resolve(walker, node):
    """Follow a reference node to the object it names."""
    seen = 0
    while chr(node.type) == 'r':
        if not 0 <= node.target < len(walker.refs) or seen > 64:
            raise WalkError('bad seed reference')
        node = walker.refs[node.target]
        seen += 1
    return node


def deref(walker, node, out=None):
    """Re-emit a subtree without reference flags or reference objects, so that
    subtrees can be spliced freely without shifting reference indices."""
    if out is None:
        out = bytearray()
    data = walker.data
    node = resolve(walker, node)
    t = chr(node.type)
    out.append(node.type)
    if t in '([<>':
        out += struct.pack('<i', len(node.kids))
        for kid in node.kids:
            deref(walker, kid, out)
    elif t == ')':
        out.append(len(node.kids))
        for kid in node.kids:
            deref(walker, kid, out)
    elif t == ':':
        for kid in node.kids:
            deref(walker, kid, out)
    elif t == '{':
        for kid in node.kids:
            deref(walker, kid, out)
        out.append(ord('0'))
    elif t == 'c':
        p = node.start + 1
        kids = iter(node.kids)
        for kind, _ in walker.layout:
            if kind == 'i':
                out += data[p:p + 4]
                p += 4
            else:
                kid = next(kids)
                deref(walker, kid, out)
                p = kid.end
    else:
        out += data[node.start + 1:node.end]
    return out


def u32(value):
    return struct.pack('<I', value & 0xffffffff)


def splice(data, start, end, new):
    return bytes(data[:start]) + bytes(new) + bytes(data[end:])


def str_obj(payload, code='s'):
    return code.encode() + u32(len(payload)) + payload


def short_ascii(text):
    return b'z' + bytes([len(text)]) + text


def varint_exc(value, start=False):
    """CPython 3.11+ exception-table varint: 6-bit chunks, 0x40 continuation,
    0x80 marks the first byte of an entry."""
    chunks = []
    value &= (1 << 36) - 1
    chunks.append(value & 63)
    value >>= 6
    while value:
        chunks.append(value & 63)
        value >>= 6
    chunks.reverse()
    out = bytearray()
    for index, chunk in enumerate(chunks):
        byte = chunk | (0x40 if index + 1 < len(chunks) else 0)
        if start and index == 0:
            byte |= 0x80
        out.append(byte)
    return bytes(out)


def constant_samples(release):
    """One or more damaged/odd constant objects of every marshal type."""
    version = release_tuple(release)
    samples = [
        ('null', b'0'), ('none', b'N'), ('false', b'F'), ('true', b'T'), ('stopiteration', b'S'),
        ('ellipsis', b'.'), ('int', b'i' + u32(0x7fffffff)), ('int_negative', b'i' + u32(0x80000000)),
        ('int64', b'I' + struct.pack('<q', -(1 << 63))),
        ('long_zero_digits', b'l' + u32(0)), ('long_unnormalized', b'l' + u32(2) + b'\x01\x00\x00\x00'),
        ('long_bad_digit', b'l' + u32(1) + b'\x00\x80'), ('long_negative_count', b'l' + u32(-2) + b'\x01\x00\x02\x00'),
        ('long_huge_count', b'l' + u32(0x7fffffff) + b'\x01\x00'),
        ('long_min_count', b'l' + u32(0x80000000) + b'\x01\x00'),
        ('float_text', b'f\x031.5'), ('float_garbage', b'f\x05abcde'), ('float_nan_text', b'f\x03nan'),
        ('float_long_length', b'f\xff' + b'9' * 255), ('binary_float_nan', b'g' + struct.pack('<d', float('nan'))),
        ('binary_float_inf', b'g' + struct.pack('<d', float('-inf'))),
        ('complex_text', b'x\x031.0\x03bad'), ('binary_complex', b'y' + struct.pack('<dd', 1.0, float('nan'))),
        ('bytes', str_obj(b'\x00\xff')), ('interned_bytes', str_obj(b'name', 't')),
        ('unicode_invalid_utf8', str_obj(b'\xff\xfe', 'u')), ('unicode_surrogate', str_obj(b'\xed\xa0\x80', 'u')),
        ('unicode_overlong', str_obj(b'\xc0\x80', 'u')), ('ascii_non_ascii', str_obj(b'\xe9t\xe9', 'a')),
        ('ascii_interned', str_obj(b'x y', 'A')), ('short_ascii_empty', b'z\x00'),
        ('short_ascii_interned_nul', b'Z\x03a\x00b'),
        ('tuple_empty', b'(' + u32(0)), ('small_tuple_null', b')\x02N0'), ('tuple_huge', b'(' + u32(0x7fffffff) + b'N'),
        ('list', b'[' + u32(1) + b'N'), ('dict_terminated', b'{' + b'i' + u32(1) + b'N' + b'0'),
        ('dict_unterminated', b'{' + b'i' + u32(1) + b'N'), ('dict_unhashable', b'{' + b'[' + u32(0) + b'N0'),
        ('set', b'<' + u32(1) + b'N'), ('frozenset_duplicates', b'>' + u32(2) + b'i' + u32(1) + b'i' + u32(1)),
        ('frozenset_unhashable', b'>' + u32(1) + b'[' + u32(0)), ('frozenset_negative', b'>' + u32(-1)),
        ('unknown', b'?'), ('reference_out_of_range', b'r' + u32(0x7ffffff0)), ('reference_negative', b'r' + u32(-1)),
        ('invalid_type', b'Q'), ('type_nul', b'\x00'), ('type_high', b'\x7f'),
    ]
    if version >= (3, 14):
        samples.append(('slice', b':NNN'))
    return samples


def instructions(code, facts):
    """Instruction starts (unit index) for wordcode, skipping inline caches."""
    starts = []
    caches = facts['caches']
    i = 0
    while i + 1 < len(code):
        starts.append(i)
        i += 2 + 2 * (caches[code[i]] if code[i] < len(caches) else 0)
    return starts


class Generator:
    def __init__(self, seed, facts_by_release):
        self.seed = seed
        self.facts = facts_by_release
        self.cases = []
        self.limits = {}

    def rng(self, *parts):
        return random.Random('%s:%s' % (self.seed, ':'.join(str(p) for p in parts)))

    def emit(self, release, seed_name, klass, detail, data):
        if len(data) > MAX_FILE:
            return
        self.cases.append(dict(release=release, seed=seed_name, klass=klass, detail=detail, data=bytes(data)))

    def seed_cases(self, release, seed_name, data, budget):
        facts = self.facts[release]
        header = facts['header']
        rng = lambda klass: self.rng(release, seed_name, klass)
        try:
            walker, root = walk(data, header, release)
        except WalkError as exc:
            self.emit(release, seed_name, 'control', 'seed not walkable: %s' % exc, data)
            return
        nodes = walker.nodes
        codes = [n for n in nodes if chr(n.type) == 'c']
        flat = bytes(data[:header]) + bytes(deref(walker, root))
        self.emit(release, seed_name, 'control', 'unchanged seed', data)
        if flat != data:
            self.emit(release, seed_name, 'control', 'seed without reference flags', flat)
        try:
            fwalker, froot = walk(flat, header, release)
        except WalkError as exc:
            raise SystemExit('internal: flattened seed does not walk: %s %s' % (seed_name, exc))
        fcodes = [n for n in fwalker.nodes if chr(n.type) == 'c']
        b = budget

        # truncation at every marshal boundary (sampled for large seeds)
        cuts = sorted(set([0, 1, 3, 4, 8, 12, header - 1, header] + [n.start for n in nodes] + [n.end for n in nodes]
                          + [n.lenoff for n in nodes if n.lenoff] + [off for n in codes for _, off in n.ints]))
        cuts = [c for c in cuts if 0 <= c < len(data)]
        r = rng('truncate')
        if len(cuts) > b['truncate']:
            cuts = sorted(cuts[:8] + r.sample(cuts[8:], b['truncate'] - 8))
        for cut in cuts:
            self.emit(release, seed_name, 'truncate', 'cut at %d of %d' % (cut, len(data)), data[:cut])

        # changed bytes
        r = rng('bytes')
        for index in range(b['bytes']):
            out = bytearray(data)
            changes = []
            for _ in range(1 + index % 4):
                at = r.randrange(header, len(out))
                if r.random() < 0.5:
                    bit = r.randrange(8)
                    out[at] ^= 1 << bit
                    changes.append('%d^%d' % (at, 1 << bit))
                else:
                    value = r.choice((0, 0xff, 0x7f, 0x80, r.randrange(256)))
                    out[at] = value
                    changes.append('%d=%d' % (at, value))
            self.emit(release, seed_name, 'bytes', ' '.join(changes), out)

        # header magic, flags and size
        magics = sorted(set(bytes.fromhex(f['magic']) for f in self.facts.values()))
        for magic in magics + [b'\0\0\0\0', data[:2] + b'\r\r', b'\xff\xff\r\n']:
            if magic != data[:4]:
                self.emit(release, seed_name, 'header', 'magic %s' % magic.hex(), magic + data[4:])
        if header == 16:
            for flags in (1, 2, 3, 4, 0x80000000, 0xffffffff):
                self.emit(release, seed_name, 'header', 'flags %#x' % flags, data[:4] + u32(flags) + data[8:])
        for value in (0, 0xffffffff, 0x7fffffff):
            self.emit(release, seed_name, 'header', 'source size %#x' % value, data[:header - 4] + u32(value) + data[header:])
        self.emit(release, seed_name, 'header', 'header only', data[:header])
        self.emit(release, seed_name, 'header', 'module is None', data[:header] + b'N')
        self.emit(release, seed_name, 'header', 'module is a tuple', data[:header] + b')\x01' + data[header:])
        self.emit(release, seed_name, 'header', 'trailing byte', data + b'N')
        self.emit(release, seed_name, 'header', 'trailing code object', data + data[header:])
        self.emit(release, seed_name, 'header', 'short header 12 bytes', data[:12] + data[header:])
        if header == 12:
            self.emit(release, seed_name, 'header', 'long header 16 bytes', data[:12] + bytes(4) + data[header:])

        # swapped type codes
        r = rng('typecode')
        pool = [n for n in nodes if n is not root]
        codes_all = [ord(c) for c in '0NFTS.iIfgxyltsuaAzZr([{<>)c?'] + [0x00, ord('Q'), 0x7f, ord(':')]
        for node in r.sample(pool, min(len(pool), b['typecode'])):
            new = r.choice([c for c in codes_all if c != node.type])
            byte = new | (FLAG_REF if node.flag else 0)
            if r.random() < 0.25:
                byte ^= FLAG_REF
            self.emit(release, seed_name, 'typecode', '%d: %r -> %r' % (node.start, chr(node.type), chr(byte & 0x7f)),
                      splice(data, node.start, node.start + 1, bytes([byte])))
        # the module code object itself flagged / unflagged
        self.emit(release, seed_name, 'typecode', 'root flag toggled',
                  splice(data, root.start, root.start + 1, bytes([data[root.start] ^ FLAG_REF])))

        # very large or negative lengths and counts
        r = rng('length')
        sized = [n for n in nodes if n.lenoff is not None and chr(n.type) != 'r']
        for node in r.sample(sized, min(len(sized), b['length'])):
            if node.lenwidth == 4:
                values = [0x7fffffff, 0xffffffff, 0x80000000, 0x10000000, node.count + 1, max(node.count - 1, 0), 0]
                value = r.choice(values)
                new = u32(value)
            else:
                value = r.choice((0, 0xff, (data[node.lenoff] + 1) & 0xff, max(data[node.lenoff] - 1, 0)))
                new = bytes([value])
            if new == data[node.lenoff:node.lenoff + node.lenwidth]:
                continue
            self.emit(release, seed_name, 'length', '%d %r count %#x' % (node.start, chr(node.type), value),
                      splice(data, node.lenoff, node.lenoff + node.lenwidth, new))

        # references: self, ancestor (cycle), forward, out of range
        r = rng('reference')
        refs = [n for n in nodes if chr(n.type) == 'r']
        total = len(walker.refs)
        parents = {}
        for n in nodes:
            for kid in n.kids:
                parents[id(kid)] = n
        for node in r.sample(refs, min(len(refs), b['reference'])):
            options = [('out of range', total), ('far out of range', total + 1000), ('negative', 0xffffffff),
                       ('max', 0x7fffffff), ('forward', min(total - 1, node.target + 1 + r.randrange(max(1, total - node.target))))]
            ancestor = parents.get(id(node))
            while ancestor is not None and ancestor.ref is None:
                ancestor = parents.get(id(ancestor))
            if ancestor is not None:
                options.append(('enclosing object (cycle)', ancestor.ref))
            for label, value in options:
                self.emit(release, seed_name, 'reference', '%d %s -> %d' % (node.start, label, value & 0xffffffff),
                          splice(data, node.lenoff, node.lenoff + 4, u32(value)))
        # a flagged container whose child refers back to it (direct cycle)
        flagged = [n for n in nodes if n.ref is not None and n.kids]
        for node in r.sample(flagged, min(len(flagged), max(2, b['reference'] // 2))):
            kid = node.kids[r.randrange(len(node.kids))]
            self.emit(release, seed_name, 'reference', '%d child refers to its container' % node.start,
                      splice(data, kid.start, kid.end, b'r' + u32(node.ref)))
        # an added reference flag shifts every later index
        plain = [n for n in nodes if not n.flag and chr(n.type) not in '0r']
        for node in r.sample(plain, min(len(plain), 3)):
            self.emit(release, seed_name, 'reference', '%d flag added' % node.start,
                      splice(data, node.start, node.start + 1, bytes([data[node.start] | FLAG_REF])))

        # bytecode damage (on the flattened seed: splices keep references valid)
        r = rng('bytecode')
        opmap = facts['opmap']
        known = set(opmap.values())
        unknown = [op for op in range(256) if op not in known]
        jumps = set(facts['hasjrel']) | set(facts['hasjabs'])
        ext = facts['extended_arg']
        pop_top = opmap.get('POP_TOP', 1)
        nop = opmap.get('NOP', 9)
        for code in r.sample(fcodes, min(len(fcodes), b['bytecode_codes'])):
            field = code.fields['code']
            if chr(field.type) not in 'stuaAzZ' or field.payload is None:
                continue
            start, end = field.payload
            body = flat[start:end]
            starts = instructions(body, facts)
            if not starts:
                continue
            label = '%s@%d' % (chr(field.type), code.start)

            def put(name, new_body):
                head = field.start
                new = bytes([flat[head]]) + (u32(len(new_body)) if field.lenwidth == 4 else bytes([min(len(new_body), 255)])) + new_body
                if field.lenwidth == 1 and len(new_body) > 255:
                    new = b's' + u32(len(new_body)) + new_body
                self.emit(release, seed_name, 'bytecode', '%s %s' % (label, name), splice(flat, field.start, field.end, new))

            at = r.choice(starts)
            for op in r.sample(unknown, min(3, len(unknown))):
                out = bytearray(body)
                out[at] = op
                put('unknown opcode %d at %d' % (op, at), bytes(out))
            put('odd length (byte dropped)', body[:-1])
            put('odd length (byte added)', body + b'\x00')
            put('empty bytecode', b'')
            put('last instruction removed', body[:starts[-1]])
            jump_sites = [s for s in starts if body[s] in jumps]
            for site in r.sample(jump_sites, min(2, len(jump_sites))):
                for value in (255, (body[site + 1] + 1) & 0xff, max(body[site + 1] - 1, 0), 0):
                    out = bytearray(body)
                    out[site + 1] = value
                    put('jump at %d arg %d' % (site, value), bytes(out))
                out = bytearray(body)
                put('jump at %d with EXTENDED_ARG 0xff' % site, bytes(out[:site]) + bytes([ext, 0xff]) + bytes(out[site:]))
            for count in (1, 3, 4, 64, 5000):
                site = r.choice(starts)
                put('%d EXTENDED_ARG before %d' % (count, site), body[:site] + bytes([ext, 0xff]) * count + body[site:])
            site = r.choice(starts)
            put('EXTENDED_ARG as last instruction', body + bytes([ext, 0x01]))
            out = bytearray(body)
            out[site:site + 2] = bytes([pop_top, 0])
            put('POP_TOP replaces %d' % site, bytes(out))
            out = bytearray(body)
            out[site:site + 2] = bytes([nop, 0])
            put('NOP replaces %d' % site, bytes(out))
            put('instruction %d duplicated' % site, body[:site + 2] + body[site:site + 2] + body[site + 2:])
            nxt = [s for s in starts if s > site]
            put('instruction %d removed' % site, body[:site] + body[nxt[0] if nxt else len(body):])
            out = bytearray(body)
            out[site + 1] = 0xff
            put('argument 255 at %d' % site, bytes(out))
            put('random body', bytes(r.randrange(256) for _ in range(len(body))))

        # code header integers (co_stacksize, co_nlocals, counts, flags, firstlineno)
        r = rng('code_fields')
        for code in r.sample(fcodes, min(len(fcodes), b['field_codes'])):
            for name, off in code.ints:
                old = struct.unpack_from('<I', flat, off)[0]
                for value in r.sample((0, 1, 255, 0x7fff, 0x7fffffff, 0xffffffff, 0x80000000, old + 1, max(old, 1) - 1), 3):
                    if value == old:
                        continue
                    self.emit(release, seed_name, 'code_fields', '%d %s %#x -> %#x' % (code.start, name, old, value),
                              splice(flat, off, off + 4, u32(value)))

        # line tables, exception tables, localspluskinds
        r = rng('tables')
        for code in r.sample(fcodes, min(len(fcodes), b['table_codes'])):
            for name in ('lnotab', 'linetable', 'exceptiontable', 'localspluskinds'):
                field = code.fields.get(name)
                if field is None or field.payload is None:
                    continue
                start, end = field.payload
                body = flat[start:end]
                variants = [('empty', b''), ('truncated', body[:len(body) // 2]), ('all 0xff', b'\xff' * max(len(body), 8)),
                            ('random', bytes(r.randrange(256) for _ in range(max(len(body), 6)))),
                            ('one byte longer', body + b'\x80'), ('odd tail', body + b'\x01')]
                if name == 'exceptiontable':
                    entry = lambda s, n, t, d: varint_exc(s, True) + varint_exc(n) + varint_exc(t) + varint_exc(d)
                    variants += [('entry past end', entry(0, 0xffff, 0, 0)), ('target past end', entry(0, 1, 0xffff, 0)),
                                 ('huge depth', entry(0, 1, 0, (0xffffff << 1) | 1)), ('huge varint', b'\xc0' + b'\x7f' * 12 + b'\x00'),
                                 ('entry without start bit', varint_exc(0) + varint_exc(1) + varint_exc(0) + varint_exc(0)),
                                 ('overlapping entries', entry(0, 4, 2, 0) + entry(2, 4, 0, 0)), ('target is own start', entry(1, 2, 1, 0))]
                if name == 'localspluskinds':
                    variants += [('kinds 0x00', b'\x00' * len(body)), ('kinds 0xff', b'\xff' * len(body)),
                                 ('kinds one short', body[:-1]), ('kinds one more', body + b'\x20')]
                if name == 'lnotab':
                    variants += [('huge deltas', b'\xff\x7f' * 64)]
                for label, new_body in variants:
                    new = b's' + u32(len(new_body)) + new_body
                    self.emit(release, seed_name, 'tables', '%d %s %s' % (code.start, name, label),
                              splice(flat, field.start, field.end, new))

        # constants of every marshal type, and deep nesting
        r = rng('constants')
        samples = constant_samples(release)
        targets = [c for c in fcodes if c.fields['consts'].kids]
        for code in r.sample(targets, min(len(targets), b['const_codes'])):
            consts = code.fields['consts']
            for label, sample in samples:
                kid = consts.kids[r.randrange(len(consts.kids))]
                self.emit(release, seed_name, 'constants', '%d const %d %s' % (code.start, kid.start, label),
                          splice(flat, kid.start, kid.end, sample))
            self.emit(release, seed_name, 'constants', '%d consts is a list' % code.start,
                      splice(flat, consts.start, consts.start + 1, b'['))
            self.emit(release, seed_name, 'constants', '%d consts is None' % code.start,
                      splice(flat, consts.start, consts.end, b'N'))
        # names / varnames / qualname / filename with odd values
        r = rng('names')
        for code in r.sample(fcodes, min(len(fcodes), b['name_codes'])):
            for field_name in ('names', 'varnames', 'localsplusnames', 'freevars', 'cellvars'):
                field = code.fields.get(field_name)
                if field is None or not field.kids:
                    continue
                kid = field.kids[r.randrange(len(field.kids))]
                for label, value in (('int', b'i' + u32(7)), ('none', b'N'), ('empty', b'z\x00'), ('space', short_ascii(b'a b')),
                                     ('digit', short_ascii(b'1x')), ('keyword', short_ascii(b'class')),
                                     ('duplicate', bytes(deref(fwalker, field.kids[0]))), ('nul', short_ascii(b'a\x00b')),
                                     ('non_ascii_bytes', str_obj(b'\xe9', 'a')), ('newline', short_ascii(b'a\nb'))):
                    self.emit(release, seed_name, 'names', '%d %s %d %s' % (code.start, field_name, kid.start, label),
                              splice(flat, kid.start, kid.end, value))
            for field_name in ('name', 'qualname', 'filename'):
                field = code.fields.get(field_name)
                if field is None:
                    continue
                for label, value in (('int', b'i' + u32(7)), ('empty', b'z\x00'), ('space', short_ascii(b'a b')),
                                     ('newline', short_ascii(b'a\ndef x():')), ('bytes', str_obj(b'name'))):
                    self.emit(release, seed_name, 'names', '%d %s %s' % (code.start, field_name, label),
                              splice(flat, field.start, field.end, value))

    def nesting_cases(self, release, seed_name, data, depths):
        facts = self.facts[release]
        header = facts['header']
        walker, root = walk(data, header, release)
        flat = bytes(data[:header]) + bytes(deref(walker, root))
        fwalker, froot = walk(flat, header, release)
        consts = froot.fields['consts']
        if not consts.kids:
            return
        kid = consts.kids[0]
        prefix, suffix = flat[froot.start:kid.start], flat[kid.end:froot.end]
        for depth in depths['tuple']:
            self.emit(release, seed_name, 'nesting', 'tuple depth %d' % depth,
                      splice(flat, kid.start, kid.end, b')\x01' * depth + b'N'))
        for depth in depths['list']:
            self.emit(release, seed_name, 'nesting', 'list depth %d' % depth,
                      splice(flat, kid.start, kid.end, (b'[' + u32(1)) * depth + b'N'))
        for depth in depths['dict']:
            self.emit(release, seed_name, 'nesting', 'dict depth %d' % depth,
                      splice(flat, kid.start, kid.end, (b'{N') * depth + b'N' + b'0' * depth))
        for depth in depths['code']:
            body = prefix * depth + flat[kid.start:kid.end] + suffix * depth
            self.emit(release, seed_name, 'nesting', 'code depth %d' % depth, flat[:header] + body)
        for count in depths['wide']:
            self.emit(release, seed_name, 'nesting', 'consts tuple of %d code objects' % count,
                      splice(flat, consts.start, consts.end, b'(' + u32(count) + flat[froot.start:froot.end] * count))


BUDGETS = {
    'full': dict(truncate=96, bytes=32, typecode=24, length=24, reference=8, bytecode_codes=3, field_codes=2,
                 table_codes=2, const_codes=1, name_codes=1),
    'gate': dict(truncate=16, bytes=6, typecode=6, length=6, reference=2, bytecode_codes=1, field_codes=1,
                 table_codes=1, const_codes=1, name_codes=1),
}
DEPTHS = {
    'full': dict(tuple=[64, 1000, 3000, 100000], list=[2000, 20000], dict=[2000], code=[8, 100, 1000, 3000], wide=[256, 2000]),
    'gate': dict(tuple=[3000, 100000], list=[20000], dict=[2000], code=[100, 3000], wide=[2000]),
}


def collect_seeds(seed_root, releases, per_release, stdlib, stdlib_per_release):
    """Deterministic selection: fixtures sorted by name, taken with a fixed
    stride; stdlib files sorted by size then name, taken with a fixed stride."""
    chosen = []
    for release in releases:
        folder = seed_root / ('py' + release.replace('.', ''))
        files = sorted(p for p in folder.glob('*.pyc'))
        if per_release and len(files) > per_release:
            step = len(files) / per_release
            files = [files[int(i * step)] for i in range(per_release)]
        chosen += [(release, 'fixture:' + p.stem, p.read_bytes()) for p in files]
        if stdlib and stdlib_per_release:
            std = Path(stdlib.replace('{tag}', release.replace('.', '')))
            if std.is_dir():
                items = sorted((p.stat().st_size, p.name, p) for p in std.glob('*.pyc') if p.stat().st_size <= 200000)
                if items:
                    step = len(items) / stdlib_per_release
                    for i in range(min(stdlib_per_release, len(items))):
                        p = items[int(i * step)][2]
                        chosen.append((release, 'stdlib:' + p.stem, p.read_bytes()))
    return chosen


def generate(seed_root, out, releases, profile, seed, per_release, stdlib, stdlib_per_release):
    facts = {}
    for release in releases:
        path = seed_root / ('py' + release.replace('.', '')) / 'facts.json'
        facts[release] = json.loads(path.read_text(encoding='utf-8'))
        assert facts[release]['release'] == release, (path, facts[release]['release'])
    generator = Generator(seed, facts)
    seeds = collect_seeds(seed_root, releases, per_release, stdlib, stdlib_per_release)
    budget = BUDGETS[profile]
    nesting_done = set()
    for release, name, data in seeds:
        if data[:4] != bytes.fromhex(facts[release]['magic']):
            continue
        generator.seed_cases(release, name, data, budget)
        if release not in nesting_done and name.startswith('fixture:'):
            try:
                generator.nesting_cases(release, name, data, DEPTHS[profile])
                nesting_done.add(release)
            except WalkError:
                pass
    out.mkdir(parents=True, exist_ok=True)
    manifest = []
    seen = {}
    for index, case in enumerate(generator.cases):
        digest = hashlib.sha256(case['data']).hexdigest()
        duplicate = seen.get((case['release'], digest))
        name = '%06d.pyc' % index
        if duplicate is None:
            seen[(case['release'], digest)] = name
            (out / name).write_bytes(case['data'])
        manifest.append(dict(id=index, file=duplicate or name, release=case['release'], seed=case['seed'], klass=case['klass'],
                             detail=case['detail'], size=len(case['data']), sha256=digest, duplicate=duplicate is not None))
    summary = dict(seed=seed, profile=profile, releases=releases, magics={facts[r]['magic']: r for r in releases},
                   seeds=len(seeds), cases=len(manifest),
                   unique_files=len(seen), classes={k: sum(m['klass'] == k for m in manifest) for k in CLASSES})
    (out / 'manifest.json').write_text(json.dumps(dict(summary=summary, cases=manifest), indent=1) + '\n', encoding='utf-8')
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--seeds', required=True, type=Path, help='folder with py36..py313 seed folders (damaged_seed_builder.py)')
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--releases', default='3.6,3.7,3.8,3.9,3.10,3.11,3.12,3.13')
    parser.add_argument('--profile', choices=sorted(BUDGETS), default='full')
    parser.add_argument('--seed', default='K27-damaged-pyc-1')
    parser.add_argument('--per-release', type=int, default=30, help='fixture seeds per release (0 = all)')
    parser.add_argument('--stdlib', default='', help='folder pattern with {tag} for a compiled stdlib sample (read-only)')
    parser.add_argument('--stdlib-per-release', type=int, default=6)
    args = parser.parse_args()
    releases = [r for r in args.releases.split(',') if r]
    releases = [r for r in releases if (args.seeds / ('py' + r.replace('.', '')) / 'facts.json').exists()]
    summary = generate(args.seeds, args.output, releases, args.profile, args.seed, args.per_release, args.stdlib,
                       args.stdlib_per_release)
    print(json.dumps(summary))
    return 0


if __name__ == '__main__':
    sys.exit(main())
