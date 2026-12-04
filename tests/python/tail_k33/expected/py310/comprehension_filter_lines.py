'Comprehension filters whose rejection edges depend on the line of a comparison.'
def joined(parts, marker):
    return ''.join([part for part in parts if part
     if part is not marker])
def visible(names, reserved):
    return [str(name) for name in names if not name.startswith('_')
     if name not in reserved]
def components(text, splitter):
    return [x for x in splitter(text) if x
     if x != '.']
def entries(names):
    return [entry[:-3] for entry in names if entry.endswith('.py')
     if entry[0] != '_']
def chosen(items, limit):
    return {item.key: item for item in items if item.ready if item.size
     if item.size < limit if item.owner}
def unique(items, seen):
    return {item for item in items if item
     if item not in seen}
