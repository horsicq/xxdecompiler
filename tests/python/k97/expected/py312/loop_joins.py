'K97 fixture: a conditional try at the end of a loop body; the if\'s join is the loop latch.'
def visit(nodes, seen):
    for node in nodes:
        if not node.live:
            continue
        try:
            seen.add(node.key)
        except TypeError:
            continue
def settle(accounts, ledger):
    for account in accounts:
        if not account.open:
            continue
        if not account.balance:
            continue
        try:
            ledger.post(account)
        except ValueError:
            ledger.reject(account)
            continue
def drain(queue, log):
    while queue:
        item = queue.pop()
        if item.ready:
            try:
                item.run()
            except RuntimeError:
                log.append(item)
def collect(groups, out):
    for group in groups:
        for member in group:
            if not member:
                continue
            try:
                out.append(member.value)
            except AttributeError:
                continue
