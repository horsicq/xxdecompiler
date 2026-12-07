# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def else_nested_try(worker, log):
    "Stop, then join."
    try:
        worker.stop()
    except OSError:
        return
    else:
        try:
            worker.join()
        except OSError:
            return


def handler_then_branch(table, key, item):
    "Drop a mapped slot."
    try:
        slot = table[item]
    except KeyError:
        return
    if slot:
        try:
            del table[slot]
        except KeyError:
            pass


def guarded_release(self):
    try:
        done = self.done
    except AttributeError:
        return
    if done:
        return
    if self.quiet:
        self.release()
    else:
        try:
            self.release()
        except:
            pass


def locked_bare_return(self, emit):
    "Emit once."
    with self.lock:
        if self.handle is None:
            return
        emit(self.handle)
        self.handle = None


def guarded_insert(self, data, sink):
    if self.ready and not self.paused:
        try:
            head = data[0:data.index(' ')]
        except ValueError:
            head = ''
        sink.append((head, data))
