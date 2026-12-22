#!/usr/bin/env python3
"""
midi2chart.py - turn one track of a MIDI file into a song[] array for the disco game.

  python midi2chart.py song.mid --list                 # show the tracks so you can pick one
  python midi2chart.py song.mid --track 3 > chart.txt  # convert track 3

Options:
  --start S / --end S     only use the part of the song between S and E seconds
  --min-gap MS            drop notes closer together than this (default 250; the buttons need time)
  --lead-in MS            time before the first note (default 2000)
  --max-notes N           stop after N notes (default 200: the board has only 4 KB of RAM)
  --lanes MODE            "pitch" (default: low notes left, high right) or "cycle" (0,1,2,3,0,...)

The buzzer plays one note at a time, so chords are reduced to their highest note.
Paste the output between the braces of song[] in main.c.
"""
import argparse, sys
import mido

def tempo_map(mid):
    ev = []
    for tr in mid.tracks:
        t = 0
        for m in tr:
            t += m.time
            if m.type == 'set_tempo':
                ev.append((t, m.tempo))
    ev.sort()
    if not ev or ev[0][0] != 0:
        ev.insert(0, (0, 500000))
    return ev

def make_ticks_to_sec(mid, tmap):
    tpb = mid.ticks_per_beat
    # cumulative seconds at each tempo change
    seg = []; sec = 0.0
    for i, (tick, tempo) in enumerate(tmap):
        seg.append((tick, sec, tempo))
        if i + 1 < len(tmap):
            sec += (tmap[i + 1][0] - tick) * tempo / 1e6 / tpb
    def conv(tick):
        for s in reversed(seg):
            if tick >= s[0]:
                return s[1] + (tick - s[0]) * s[2] / 1e6 / tpb
        return 0.0
    return conv

def track_notes(track, conv):
    """list of (start_sec, end_sec, pitch)"""
    out, on, t = [], {}, 0
    for m in track:
        t += m.time
        if m.type == 'note_on' and m.velocity > 0:
            on.setdefault((m.channel, m.note), t)
        elif m.type in ('note_off', 'note_on'):
            k = (m.channel, m.note)
            if k in on:
                out.append((conv(on.pop(k)), conv(t), m.note))
    out.sort()
    return out

def track_name(track, i):
    for m in track:
        if m.type == 'track_name':
            return m.name
        if m.type == 'instrument_name':
            return m.name
    return 'track %d' % i

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('midi'); ap.add_argument('--list', action='store_true')
    ap.add_argument('--track', type=int); ap.add_argument('--start', type=float, default=0)
    ap.add_argument('--end', type=float, default=1e9); ap.add_argument('--min-gap', type=int, default=250)
    ap.add_argument('--lead-in', type=int, default=2000); ap.add_argument('--max-notes', type=int, default=200)
    ap.add_argument('--lanes', choices=['pitch', 'cycle'], default='pitch')
    a = ap.parse_args()

    mid = mido.MidiFile(a.midi)
    conv = make_ticks_to_sec(mid, tempo_map(mid))

    if a.list:
        print("idx  notes  max-chord  pitch range  length(s)  name")
        for i, tr in enumerate(mid.tracks):
            ns = track_notes(tr, conv)
            if not ns:
                continue
            starts = {}
            for s, e, p in ns: starts.setdefault(round(s, 3), 0); starts[round(s, 3)] += 1
            print("%3d  %5d  %9d  %4d..%-4d   %8.1f   %s" % (
                i, len(ns), max(starts.values()), min(n[2] for n in ns), max(n[2] for n in ns),
                max(n[1] for n in ns), track_name(tr, i)))
        return

    if a.track is None:
        sys.exit("pick a track with --track N (see --list)")
    ns = [n for n in track_notes(mid.tracks[a.track], conv) if a.start <= n[0] <= a.end]

    # one note at a time: keep the highest note when several start together
    mono = {}
    for s, e, p in ns:
        k = round(s, 3)
        if k not in mono or p > mono[k][2]:
            mono[k] = (s, e, p)
    ns = [mono[k] for k in sorted(mono)]

    # drop notes that are too close together for a player to follow
    kept, last = [], -1e9
    for s, e, p in ns:
        if (s - last) * 1000 >= a.min_gap:
            kept.append((s, e, p)); last = s
    kept = kept[:a.max_notes]
    if not kept:
        sys.exit("no notes found in that track/range")

    t0 = kept[0][0]
    pitches = sorted({p for _, _, p in kept})
    rows = []
    for i, (s, e, p) in enumerate(kept):
        ms = round((s - t0) * 1000) + a.lead_in
        lane = (i % 4) if a.lanes == 'cycle' else min(3, pitches.index(p) * 4 // len(pitches))
        freq = round(440 * 2 ** ((p - 69) / 12))
        rows.append((ms, lane, freq))

    for k in range(0, len(rows), 4):
        print("    " + " ".join("{%d,%d,%d}," % r for r in rows[k:k + 4]))
    sys.stderr.write("%d notes, last at %d ms, pitch range %d..%d\n" %
                     (len(rows), rows[-1][0], pitches[0], pitches[-1]))

if __name__ == '__main__':
    main()
