"""Narrow, checked source adaptations for GPCP; native ODCs stay authoritative."""

def adapt(module, source):
    if module == "O3baseStrings":
        # HexValid guarantees the alternatives, but GPCP cannot prove that
        # across the call. Explicitly reject the unreachable invalid digit.
        old = 'ELSIF (s[i] >= "a") & (s[i] <= "f") THEN d := ORD(s[i]) - ORD("a") + 10\n\t\t\t\tEND;'
        new = old.replace("\n\t\t\t\tEND;", "\n\t\t\t\tELSE RETURN 0\n\t\t\t\tEND;")
        if source.count(old) != 1:
            raise ValueError("O3baseStrings HexToInt source changed; review JVM adaptation")
        source = source.replace(old, new)
    return source
