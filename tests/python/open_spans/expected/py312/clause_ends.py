'Tests at the end of a protected clause inside a loop.'
def collect(actions, groups, seen, slots):
    for group in groups:
        if not group.members:
            raise ValueError(group)
        if group.hidden:
            continue
        try:
            start = actions.index(group.members[0])
        except ValueError:
            continue
        end = start + len(group.members)
        if not actions[start:end] == group.members:
            continue
        seen.update(group.members)
        slots[start, end] = group
    return slots
def collect_flat(actions, groups, seen, slots):
    for group in groups:
        try:
            start = actions.index(group.members[0])
        except ValueError:
            continue
        end = start + len(group.members)
        if not actions[start:end] == group.members:
            continue
        seen.update(group.members)
        slots[start, end] = group
    return slots
def first_signature(order, build):
    for base in order:
        try:
            text = base.signature_text
        except AttributeError:
            continue
        if not text:
            continue
        return build(text)
def note_signatures(order, build):
    for base in order:
        try:
            text = base.signature_text
        except AttributeError:
            continue
        if not text:
            continue
        build(text)
