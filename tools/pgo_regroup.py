#!/usr/bin/env python3
"""Move a PGO profile of the recompiled game to a new split of the generated files.

GCC stores counts per object file (renut_recomp.<N>.cpp.gcda). Code generation that shares the same functions out over
the files differently leaves almost every function's counts in the wrong file, where the compiler does not look for
them. Each record is keyed by a hash of the function's assembler name, so it can be moved to the file that has the
function now. Functions whose code changed are still rejected by the compiler's own checksum.

Usage: pgo_regroup.py <old profile dir> <new generated dir> <output dir> [<old root> <new root>]
<old root>/<new root>: the two checkouts' folders, for profiles named after an absolute source path.

Then: pgo_regroup.py --statics <build folder> <output dir>, after compiling the non-game objects there with
-DBANJO_PGO_REPORT=ON (it writes the .gcno files). Delete those objects before the real build: ninja does not track
the profile files.
"""
import re
import struct
import sys
from pathlib import Path

SUMMARY, FUNCTION = 0xA1000000, 0x01000000
PREFIX = "CMakeFiles#renut_recomp.dir#generated#renut_recomp."


def read(path):
    data = path.read_bytes()
    summary, functions, i = b"", [], 16
    while i + 8 <= len(data):
        tag, length = struct.unpack_from("<Ii", data, i)
        if tag == 0:
            break
        size = max(length, 0)  # a negative length: all counts zero, no payload
        record = data[i : i + 8 + size]
        i += 8 + size
        if tag == SUMMARY:
            summary = record
        elif tag == FUNCTION:
            functions.append([struct.unpack_from("<I", record, 8)[0] if size else None, bytearray(record)])
        else:
            functions[-1][1] += record
    return data[:16], summary, functions


def profile_id(name):
    """GCC's coverage_compute_profile_id of a public function."""
    crc = 0
    for byte in name.encode() + b"\0":
        value = byte << 24
        for _ in range(8):
            feedback = 0x04C11DB7 if (value ^ crc) & 0x80000000 else 0
            crc = ((crc << 1) ^ feedback) & 0xFFFFFFFF
            value = (value << 1) & 0xFFFFFFFF
    return crc & 0x7FFFFFFF


def mangle_root(root):
    return str(Path(root)).replace("\\", "/").replace(":", "_").replace(" ", "_").replace("/", "#")


def read_gcno(path):
    """ident -> (cfg_checksum, lineno_checksum, assembler name) of each function the compiler instrumented."""
    data = path.read_bytes()
    word = lambda i: struct.unpack_from("<I", data, i)[0]
    i = 16
    i += 4 + word(i)  # the compile's working directory
    i += 4  # has_unexecuted_blocks
    functions = {}
    while i + 8 <= len(data):
        tag, length = word(i), word(i + 4)
        if tag == FUNCTION:
            ident, lineno, cfg = struct.unpack_from("<III", data, i + 8)
            size = word(i + 20)
            functions[ident] = (cfg, lineno, data[i + 24 : i + 24 + size - 1].decode(errors="replace"))
        i += 8 + length
    return functions


def statics(build, profile):
    """Functions private to a file are keyed by their line number too. Reattach records whose key is gone to the new
    function with the same control-flow checksum, only where exactly one of each carries it."""
    moved = files = 0
    for gcno in build.rglob("*.gcno"):
        gcda = profile / (gcno.relative_to(build).as_posix().replace("/", "#")[: -len(".gcno")] + ".gcda")
        if "renut_recomp.dir" in gcda.name or not gcda.exists():
            continue
        new = read_gcno(gcno)
        header, summary, functions = read(gcda)
        records = {ident: record for ident, record in functions if ident is not None}
        wanted, spare = {}, {}
        for ident, (cfg, _, _) in new.items():
            if ident not in records:
                wanted.setdefault(cfg, []).append(ident)
        for ident, record in records.items():
            if ident not in new and len(record) > 28:
                spare.setdefault(struct.unpack_from("<I", record, 16)[0], []).append(ident)
        changed = 0
        for cfg, idents in wanted.items():
            if len(idents) == 1 and len(spare.get(cfg, [])) == 1:
                record = bytearray(records.pop(spare[cfg][0]))
                struct.pack_into("<II", record, 8, idents[0], new[idents[0]][1])
                records[idents[0]] = record
                changed += 1
        if changed:
            gcda.write_bytes(header + summary + b"".join(records.values()) + b"\0\0\0\0")
            moved += changed
            files += 1
    print(f"{moved} records reattached in {files} files")


def main():
    if sys.argv[1] == "--statics":
        statics(Path(sys.argv[2]), Path(sys.argv[3]))
        return
    old, generated, out = (Path(a) for a in sys.argv[1:4])
    roots = [mangle_root(a) + "#" for a in sys.argv[4:6]]
    out.mkdir(exist_ok=True)

    files = {}
    for path in generated.glob("renut_recomp.*.cpp"):
        text = path.read_text(encoding="utf-8", errors="replace")
        files[path.name] = re.findall(r"^DEFINE_REX_FUNC\((\w+)\)", text, re.M)
    ids = {n: profile_id("__imp__" + n) for names in files.values() for n in names}
    game = set(ids.values())

    records, others, header, summary, copied = {}, {}, None, b"", 0
    for path in sorted(old.glob("*.gcda")):
        if not path.name.startswith(PREFIX):
            name = path.name
            if len(roots) == 2:
                name = name.replace(roots[0], roots[1])
            (out / name).write_bytes(path.read_bytes())
            copied += 1
            continue
        header, summary, functions = read(path)
        for ident, record in functions:
            if ident is None:
                continue
            target = records if ident in game else others
            if ident not in target or len(record) > len(target[ident]):
                target[ident] = record

    found = hot = 0
    shared = b"".join(others.values())  # inline helpers: every file may emit them
    for source, names in files.items():
        body = bytearray(header + summary)
        for name in names:
            record = records.get(ids[name])
            if record is not None:
                body += record
                found += 1
                hot += len(record) > 28  # FUNCTION (20) + a counter header (8); all-zero counters add no more
        body += shared + b"\0\0\0\0"
        (out / f"CMakeFiles#renut_recomp.dir#generated#{source}.gcda").write_bytes(body)

    print(f"{len(files)} generated files, {len(ids)} functions, {found} with a record ({hot} ran in training)")
    print(f"{len(others)} other records shared, {copied} other profile files copied")


if __name__ == "__main__":
    main()
