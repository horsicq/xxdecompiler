'Original exception-coverage fixtures. Compile only.'
def return_edges(flag, service):
    try:
        if flag:
            service.open()
            return None
        service.flush()
    except OSError:
        service.reset()
        raise
def manager_exit(service):
    with service:
        return service.read()
def nested_handlers(service):
    try:
        try:
            service.read()
        except KeyError:
            service.reset()
        service.flush()
        return None
    except OSError:
        service.close()
        return None
def finally_exit(service):
    try:
        service.read()
    finally:
        service.close()
def literal_return(reader):
    try:
        value = reader.next()
        reader.check(value)
    except OSError:
        return 5
    return 7
def inline_values(items):
    return [item + 1 for item in items if item]
def delegation(items):
    (yield from items)
    return None
pass
async def nested_async_exit(first, second, value):
    async with first:
        async with second:
            if value:
                return await use(value)
def split_group(action, handled):
    try:
        action()
    except* ValueError as error:
        handled(error)
def manager_continue(items, guard):
    for item in items:
        with guard:
            continue
    return items
pass
price_index = lambda records: {entry.code: entry.price + 3 for entry in records}
active_tags = lambda records: {entry.tag for entry in records if entry.active}
