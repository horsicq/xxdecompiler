# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Whole statements inside one protected suite."""


def quit_session(link, expected):
    try:
        code, message = link.command('QUIT')
        if code != expected:
            raise ValueError(code, message)
    except KeyError:
        pass
    finally:
        link.close()


def take_slot(pool, wait, patience, clock):
    if not wait and patience is not None:
        raise ValueError('patience needs a waiting caller')
    taken = False
    deadline = None
    with pool.guard:
        while pool.free == 0:
            if not wait:
                break
            if patience is not None:
                if deadline is None:
                    deadline = clock() + patience
                else:
                    patience = deadline - clock()
                    if patience <= 0:
                        break
            pool.guard.wait(patience)
        else:
            pool.free -= 1
            taken = True
    return taken


def copy_lines(channel, command, sink, limit, verbose):
    with channel.transfer(command) as stream:
        while 1:
            line = stream.readline(limit + 1)
            if len(line) > limit:
                raise ValueError('line too long')
            if verbose > 2:
                sink.note(line)
            if not line:
                break
            if line[-2:] == '\r\n':
                line = line[:-2]
            elif line[-1:] == '\n':
                line = line[:-1]
            sink.accept(line)
        if channel.secure is not None and isinstance(stream, channel.secure):
            stream.unwrap()
    return channel.reply()


def join_parts(first, rest, separators, colon):
    try:
        if not rest:
            first[:0] + separators
        drive, path = first.split(colon)
        for part in rest:
            head, tail = part.split(colon)
            if tail and tail[0] in separators:
                if head or not drive:
                    drive = head
                path = tail
                continue
            elif head and head != drive:
                if head.lower() != drive.lower():
                    drive = head
                    path = tail
                    continue
                drive = head
            if path and path[-1] not in separators:
                path = path + separators[0]
            path = path + tail
        return drive + path
    except (TypeError, AttributeError):
        first.explain(rest)
        raise
