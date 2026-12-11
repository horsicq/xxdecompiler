'K95 fixture: nested ifs that fall off the end of a function (3.10/3.11 copies).'
def add_tag(self, tag):
    'Add a tag.'
    if isinstance(tag, str):
        if tag not in self.tags:
            self.tags.append(tag)
        else:
            pass
    else:
        raise TypeError('tag must be a string: %s' % type(tag))
def report(self, out, example):
    'Report an example.'
    if self.verbose:
        if example.want:
            out('Trying:\x0a' + example.source)
        else:
            out('Nothing expected\x0a')
    else:
        pass
def explicit_tag(self, tag):
    'Near miss: an explicit return None of its own.'
    if isinstance(tag, str):
        if tag not in self.tags:
            self.tags.append(tag)
            return None
        return None
    raise TypeError('tag must be a string: %s' % type(tag))
def one_line(self, file):
    'Near miss: a one-line early return.'
    if self.done:
        return None
    limit = self.limit
    if limit:
        if file.tell() > limit:
            self.roll()
