#!/usr/bin/env python3
"""Generate simple case-mapping spans from Unicode 17.0.0 UnicodeData.txt.

Reads --unicode-data, or downloads the public file. Writes
include/nostd/detail/unicode_case.hpp and checks every scalar against that file.
Does not use SpecialCasing.txt: mappings stay one code point to one code point.
"""

import argparse
import re
import sys
import urllib.request
from pathlib import Path

UNICODE_VERSION = "17.0.0"
UNICODE_URL = f"https://www.unicode.org/Public/{UNICODE_VERSION}/ucd/UnicodeData.txt"
UNICODE_MAX = 0x10FFFF
ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "include" / "nostd" / "detail" / "unicode_case.hpp"

SPAN_RE = re.compile(
    r"\{\s*(0x[0-9A-Fa-f]+)u\s*,\s*(0x[0-9A-Fa-f]+)u\s*,\s*(\d+)\s*,\s*(-?\d+)\s*\}"
)


def download_unicode_data(destination):
    print(f"downloading {UNICODE_URL}")
    urllib.request.urlretrieve(UNICODE_URL, destination)


def load_mappings(path):
    lower = {}
    upper = {}
    with path.open("r", encoding="utf-8") as handle:
        for line_number, line in enumerate(handle, start=1):
            line = line.strip()
            if not line:
                continue
            fields = line.split(";")
            if len(fields) < 14:
                raise SystemExit(f"{path}:{line_number}: expected at least 14 fields")
            code_point = int(fields[0], 16)
            if code_point < 0x80:
                continue
            simple_upper = fields[12]
            simple_lower = fields[13]
            if simple_lower:
                mapped = int(simple_lower, 16)
                if mapped != code_point:
                    lower[code_point] = mapped
            if simple_upper:
                mapped = int(simple_upper, 16)
                if mapped != code_point:
                    upper[code_point] = mapped
    return lower, upper


def coalesce(mapping):
    pairs = [(code_point, mapping[code_point] - code_point) for code_point in sorted(mapping)]
    spans = []
    index = 0
    count = len(pairs)
    while index < count:
        code_point, delta = pairs[index]
        end = index
        while (
            end + 1 < count
            and pairs[end + 1][0] == pairs[end][0] + 1
            and pairs[end + 1][1] == delta
        ):
            end += 1
        if end > index:
            spans.append((code_point, pairs[end][0], 1, delta))
            index = end + 1
            continue

        end = index
        while (
            end + 1 < count
            and pairs[end + 1][0] == pairs[end][0] + 2
            and pairs[end + 1][1] == delta
        ):
            end += 1
        if end > index:
            spans.append((code_point, pairs[end][0], 2, delta))
            index = end + 1
            continue

        spans.append((code_point, code_point, 1, delta))
        index += 1
    return spans


def validate_spans(spans, label):
    previous_last = -1
    for first, last, stride, delta in spans:
        if stride not in (1, 2):
            raise SystemExit(f"{label}: stride {stride} is not 1 or 2")
        if first < 0x80 or first > last or last > UNICODE_MAX:
            raise SystemExit(f"{label}: bad range U+{first:04X}..U+{last:04X}")
        if first <= previous_last:
            raise SystemExit(f"{label}: U+{first:04X} overlaps U+{previous_last:04X}")
        if delta < -0x80000000 or delta > 0x7FFFFFFF:
            raise SystemExit(f"{label}: delta {delta} does not fit in s32")
        previous_last = last


def lookup(code_point, spans):
    lo = 0
    hi = len(spans)
    while lo < hi:
        mid = lo + (hi - lo) // 2
        if spans[mid][0] <= code_point:
            lo = mid + 1
        else:
            hi = mid
    if lo == 0:
        return code_point
    first, last, stride, delta = spans[lo - 1]
    if code_point > last or (code_point - first) % stride != 0:
        return code_point
    return code_point + delta


def apply_case(code_point, spans, ascii_first, ascii_last, ascii_delta):
    if code_point < 0x80:
        if ascii_first <= code_point <= ascii_last:
            return code_point + ascii_delta
        return code_point
    return lookup(code_point, spans)


def expected(code_point, mapping, ascii_first, ascii_last, ascii_delta):
    if code_point < 0x80:
        if ascii_first <= code_point <= ascii_last:
            return code_point + ascii_delta
        return code_point
    return mapping.get(code_point, code_point)


def check_mappings(spans, mapping, label, ascii_first, ascii_last, ascii_delta):
    for code_point in range(UNICODE_MAX + 1):
        got = apply_case(code_point, spans, ascii_first, ascii_last, ascii_delta)
        want = expected(code_point, mapping, ascii_first, ascii_last, ascii_delta)
        if got != want:
            raise SystemExit(
                f"{label} U+{code_point:04X}: got U+{got:04X}, UnicodeData says U+{want:04X}"
            )


def format_spans(name, spans):
    firsts = [f"0x{first:04X}u" for first, _, _, _ in spans]
    lasts = [f"0x{last:04X}u" for _, last, _, _ in spans]
    strides = [str(stride) for _, _, stride, _ in spans]
    deltas = [str(delta) for _, _, _, delta in spans]
    first_width = max(len(token) for token in firsts)
    last_width = max(len(token) for token in lasts)
    stride_width = max(len(token) for token in strides)
    delta_width = max(len(token) for token in deltas)
    lines = [
        f"inline constexpr usize {name}_SIZE = {len(spans)};",
        f"inline constexpr Case_Span {name}[{name}_SIZE] = {{",
    ]
    for first, last, stride, delta in zip(firsts, lasts, strides, deltas):
        lines.append(
            "        {"
            f"{first:>{first_width}}, "
            f"{last:>{last_width}}, "
            f"{stride:>{stride_width}}, "
            f"{delta:>{delta_width}}}},"
        )
    lines.append("};")
    return "\n".join(lines)


def render(lower_spans, upper_spans):
    return (
        "// Included by nostd/unicode.hpp inside namespace nostd. Do not include directly.\n"
        f"// Generated from Unicode {UNICODE_VERSION} UnicodeData.txt simple case mappings.\n"
        "// Regenerate with tools/generate_unicode_case.py. Do not edit.\n"
        "// Simple mappings only: ß stays ß, and Σ lowercases to σ.\n"
        "\n"
        f"{format_spans('LOWER_SPANS', lower_spans)}\n"
        "\n"
        f"{format_spans('UPPER_SPANS', upper_spans)}\n"
    )


def parse_array(text, name):
    size_match = re.search(rf"inline constexpr usize {name}_SIZE = (\d+);", text)
    if size_match is None:
        raise SystemExit(f"missing {name}_SIZE")
    size = int(size_match.group(1))

    marker = f"inline constexpr Case_Span {name}[{name}_SIZE] = {{"
    start = text.index(marker) + len(marker)
    end = text.index("};", start)
    spans = []
    for match in SPAN_RE.finditer(text[start:end]):
        spans.append(
            (
                int(match.group(1), 16),
                int(match.group(2), 16),
                int(match.group(3), 10),
                int(match.group(4), 10),
            )
        )
    if not spans:
        raise SystemExit(f"parsed no spans from {name}")
    if size != len(spans):
        raise SystemExit(f"{name}_SIZE is {size}, but {len(spans)} spans were parsed")
    return spans


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--unicode-data",
        type=Path,
        help="Path to UnicodeData.txt. Downloads Unicode 17.0.0 when omitted.",
    )
    parser.add_argument("--output", type=Path, default=OUTPUT, help="Generated header path.")
    args = parser.parse_args()

    temporary = None
    data_path = args.unicode_data
    if data_path is None:
        import tempfile

        temporary = tempfile.NamedTemporaryFile(prefix="UnicodeData-", suffix=".txt", delete=False)
        temporary.close()
        data_path = Path(temporary.name)
        try:
            download_unicode_data(data_path)
        except Exception as error:
            raise SystemExit(f"failed to download UnicodeData.txt: {error}") from error

    try:
        lower_map, upper_map = load_mappings(data_path)
        lower_spans = coalesce(lower_map)
        upper_spans = coalesce(upper_map)
        validate_spans(lower_spans, "lower")
        validate_spans(upper_spans, "upper")

        text = render(lower_spans, upper_spans)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(text, encoding="utf-8", newline="\n")

        parsed_lower = parse_array(text, "LOWER_SPANS")
        parsed_upper = parse_array(text, "UPPER_SPANS")
        if parsed_lower != lower_spans or parsed_upper != upper_spans:
            raise SystemExit("generated header does not parse back to the spans")

        check_mappings(parsed_lower, lower_map, "to_lower", 0x41, 0x5A, 32)
        check_mappings(parsed_upper, upper_map, "to_upper", 0x61, 0x7A, -32)
    finally:
        if temporary is not None:
            data_path.unlink(missing_ok=True)

    print(
        f"wrote {args.output} "
        f"({len(lower_spans)} lower spans, {len(upper_spans)} upper spans)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
