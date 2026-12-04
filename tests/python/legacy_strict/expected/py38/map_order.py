def mapping(records):
    return {name: score for (name, score) in records}
def effectful_mapping(records):
    return {label(record): measure(record) for record in records if record}
