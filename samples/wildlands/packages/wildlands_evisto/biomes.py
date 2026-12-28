MEADOW, WOODLAND, HIGHLANDS, RIVERBANK = range(4)
BIOME_NAMES = ("Sunlit meadow", "Pine woodland", "Rocky highlands", "Riverbank")


def classify(x, z, bank, height, damp, sea):
    if bank < 5 and height <= sea+2:
        return RIVERBANK
    if max(abs(x-18), abs(z-18)) <= 4:
        return MEADOW
    if x >= 23.5+3*(damp-.5):
        return HIGHLANDS
    if z >= 21.5+5*(.5-damp) or damp > .72:
        return WOODLAND
    return MEADOW
