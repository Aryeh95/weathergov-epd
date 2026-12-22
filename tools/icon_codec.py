"""How the 196 px icons are packed; unpacked by icons/packed_icon.h."""
import itertools


def pack(data, stride, above):
    data = bytes(data)
    rows = bytes(b ^ (data[i - stride] if i >= stride else above)
                 for i, b in enumerate(data))
    bits = "".join(format(b, "08b") for b in rows)
    out = bytearray()
    if bits[0] == "1":
        out.append(0)  # the first run is of zeros
    for _, run in itertools.groupby(bits):
        n = len(list(run))
        out += b"\xff" * (n // 255)
        out.append(n % 255)
    return bytes(out)


def c_array(name, data):
    lines = ["const uint8_t %s[] PROGMEM = {" % name]
    for k in range(0, len(data), 32):
        lines.append("  " + ",".join("%d" % b for b in data[k:k + 32]) + ",")
    return "\n".join(lines + ["};"])
