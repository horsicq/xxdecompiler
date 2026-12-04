def skip_spaces(text, stops):
    tokens = []
    while text and text[0] != ';':
        if text[0] in stops:
            tokens.append(text[0])
            text = text[1:]
        else:
            head, text = split_word(text)
            tokens.append(head)
    return tokens, text
def drain(queue, limit):
    while queue and limit > 0:
        if queue[0] is None:
            queue.pop(0)
    return queue
def split_word(text):
    return text[:1], text[1:]
