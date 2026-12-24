import argparse
from pathlib import Path
import re
import struct


def memory_map(path):
    data = path.read_bytes()
    if len(data) < 8:
        raise ValueError("Missing EFI memory map header.")
    count, = struct.unpack_from("<Q", data)
    if not count or len(data) != 8 + count * 32:
        raise ValueError("Incomplete EFI memory map.")
    ranges = []
    for kind, base, pages, attributes in struct.iter_unpack("<QQQQ", data[8:]):
        end = base + pages * 4096
        if not pages or base % 4096 or end > 1 << 64:
            raise ValueError("Invalid EFI descriptor.")
        ranges.append((base, end, kind, attributes))
    ranges.sort()
    if any(left[1] > right[0] for left, right in zip(ranges, ranges[1:])):
        raise ValueError("Overlapping EFI descriptors.")
    return ranges


def fixed_no_map_regions(path):
    source = path.read_text(encoding="utf-8")
    reserved = re.search(r"^\treserved-memory\s*\{(.*?)^\t\};", source, re.MULTILINE | re.DOTALL)
    if not reserved or not re.search(r"#address-cells\s*=\s*<0x0*2>", reserved[1]) or not re.search(
        r"#size-cells\s*=\s*<0x0*2>", reserved[1]
    ):
        raise ValueError("Expected the two-cell reserved-memory node in Kunzite's device tree.")

    nodes = re.finditer(r"^\t{2}([^\s{}]+)\s*\{(.*?)^\t{2}\};", reserved[1], re.MULTILINE | re.DOTALL)
    for node in nodes:
        name, properties = node.groups()
        if "no-map;" not in properties or 'status = "disabled"' in properties:
            continue
        reg = re.search(r"\breg\s*=\s*<([^>]+)>", properties)
        if not reg:
            continue  # Dynamic reservations have no fixed location to compare.
        cells = [int(value, 0) for value in reg[1].split()]
        if not cells or len(cells) % 4:
            raise ValueError(f"Incorrect address or size for {name}.")
        for i in range(0, len(cells), 4):
            high, low, size_high, size_low = cells[i:i + 4]
            start = high << 32 | low
            size = size_high << 32 | size_low
            if size:
                yield name, start, start + size


def main():
    parser = argparse.ArgumentParser(description="Compare fixed DT no-map reservations with the EFI memory map.")
    parser.add_argument("map", type=Path)
    parser.add_argument("dts", type=Path)
    args = parser.parse_args()
    ranges = memory_map(args.map)
    reserved = list(fixed_no_map_regions(args.dts))
    if not reserved:
        raise SystemExit("No fixed no-map reservations parsed.")

    reclaimable = {1, 2, 3, 4, 7}
    print(f"Compared {len(ranges)} EFI descriptors with {len(reserved)} fixed no-map reservations.")
    overlaps = 0
    for name, start, end in reserved:
        for base, limit, kind, attributes in ranges:
            lo, hi = max(start, base), min(end, limit)
            if lo >= hi or kind not in reclaimable:
                continue
            overlaps += 1
            print(f"{name}  0x{lo:016x}..0x{hi - 1:016x}  EFI type {kind}, attrs 0x{attributes:x}")
    if not overlaps:
        print("No overlaps with conventional, loader or boot-service memory.")


if __name__ == "__main__":
    main()
