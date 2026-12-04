def choose(writer, enabled):
    if writer.channel >= 2:
        writer.send(upper if enabled else lower)
        return None
    else:
        writer.send(left if enabled else right)
