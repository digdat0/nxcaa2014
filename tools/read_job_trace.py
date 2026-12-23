"""Decode jobs_*.bin. Default: first null object's history, plus waits and nulls."""
import argparse
import struct
from pathlib import Path

EVENTS = """
pop object pool next startTickLow
push object pool oldHead linkOffset
publish node signal previous generation
detach head signal generation
context job callback worker arg
normal job callback arg0 arg1
begin job generation earlyGeneration worker
complete node callback arg context
immediate node callback arg context
race node callback arg context
claim node oldStamp oldNext walkNext
claimImmediate node oldStamp oldNext
clear node pool
increment job count signal
bind node callback job signal
compare node stamp expected observed
bindAlt node callback job signal
bindOther node callback arg manager
decrement job count node
init job callback arg withContext
release job count worker
run job worker
wait job expected observed head
""".strip().splitlines()


def decode(data):
    magic, hz, now, first, threads, capacity = struct.unpack_from('<6Q', data)
    if magic != 0x3153424f4a41434e or not hz:
        raise ValueError('Unrecognized jobs file')
    guests = struct.unpack_from('<32I', data, 48)
    rows = []
    for lane, seq, low, high, *values in struct.iter_unpack('<8I', data[176:]):
        kind = high >> 24
        if not 1 <= lane <= 32 or not 1 <= kind <= len(EVENTS):
            raise ValueError('Invalid record')
        tick = ((high & 0xffffff) << 32) | low
        rows.append((tick, lane, seq, kind, values))
    return sorted(rows), hz, first or now, guests, threads, capacity


def is_null(row):
    return row[3] in (5, 8, 9, 10) and row[4][1] == 0


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('file', type=Path)
    p.add_argument('--all', action='store_true')
    p.add_argument('--address', type=lambda s: int(s, 16), action='append')
    args = p.parse_args()
    rows, hz, origin, guests, threads, capacity = decode(args.file.read_bytes())
    bad = [r for r in rows if is_null(r)]
    focus = set(args.address or (bad[0][4][:1] if bad else []))
    if not args.address and focus:
        for _, _, _, k, v in rows:
            if k in (15, 17) and v[0] in bad[0][4][:1]:
                focus.update([v[2], v[3], v[3]-8])
        focus.discard(0)
    print(f'{len(rows)} records, {len(bad)} null calls, {threads} threads, {capacity} slots/thread')
    if threads > len(guests):
        print('WARNING: thread capacity exceeded')
    print('Times in microseconds from trigger or stall snapshot. Timestamps are observations, not a total CAS order.')
    for row in rows:
        tick, lane, seq, kind, values = row
        if focus and not args.all and not is_null(row) and kind != 23 and not focus.intersection(values):
            continue
        name, *fields = EVENTS[kind - 1].split()
        detail = ' '.join(f'{k}={v:08X}' for k, v in zip(fields, values))
        if kind == 1:
            detail += f' elapsedTicks={(tick-values[3]) & 0xffffffff}'
        flag = ' NULL' if is_null(row) else ''
        print(f'{(tick-origin)*1e6/hz:11.3f} T{lane:02}/{guests[lane-1]:08X} #{seq} {name} {detail}{flag}')


if __name__ == '__main__':
    main()
