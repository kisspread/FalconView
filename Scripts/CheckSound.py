"""Check audio and interactions from the UE runs. Standard library only."""
import csv
import json
import math
import sys
import wave
from array import array
from pathlib import Path
from statistics import mean

root = Path(__file__).resolve().parents[1] / "Saved" / "Sound"


def read_table(name):
    with (root / (name + ".csv")).open(encoding="utf-8-sig") as f:
        return [{key: float(v) for key, v in r.items()} for r in csv.DictReader(f)]


def check_pcm(name, frames=None):
    with wave.open(str(root / (name + ".wav")), "rb") as w:
        assert (w.getnchannels(), w.getframerate(), w.getsampwidth()) == (2, 48000, 2)
        if frames:
            assert w.getnframes() == frames * 800, name
        pcm = array("h", w.readframes(w.getnframes()))
    peak = max(map(abs, pcm))
    assert 1000 < peak < 32767
    assert pcm[::2] != pcm[1::2], name
    rms = math.sqrt(sum(x*x for x in pcm)/len(pcm))
    assert rms > 70
    # One quiet passage is expected when the telephoto view closes in.
    for i in range(0, len(pcm)-48000, 48000):
        assert max(map(abs, pcm[i:i+48000])) > 40, (name, i/96000)
    return dict(seconds=round(len(pcm)/96000, 4), peak=round(peak/32768, 5),
                rms=round(rms/32768, 5))


def average(rows, key, start, end):
    return mean(r[key] for r in rows if start < r['route'] < end)


def crest(rows, key):
    return max(rows, key=lambda r: r[key])["seconds"]


rail, pilot, turn = [read_table(name) for name in ("Flight", "Pilot", "Turn")]
assert len(rail) == 37*60 and len(turn) == 6*60
assert average(rail, 'airRms', 17, 19) > 3 * average(rail, 'airRms', .1, 1.3)
assert average(pilot, 'airRms', .1, 1.3) < .76 * average(rail, 'airRms', .1, 1.3)
assert average(pilot, 'wingRms', 1.3, 2.3) > 2 * average(rail, 'wingRms', 1.3, 2.3)
assert average(pilot, 'river', 23, 24) < .8 * average(rail, 'river', 23, 24)
assert max(r['sweep'] for r in rail if 6.75 < r['route'] < 6.9) < .4
for rows in (rail, pilot):
    assert max(r['flockRms'] for r in rows if r['route'] < 18) < 1e-5
    assert max(r['flockRms'] for r in rows) > .05
    assert abs(crest(rows, 'lead') - crest(rows, 'flockRms')) < .19
    assert max(r['falls'] for r in rows) > .75
assert abs(crest(rail, 'wake') - crest(pilot, 'wake')) > .5
assert turn[-1]['route'] < turn[0]['route'] < max(r['route'] for r in turn)
assert max(r['speed'] for r in turn) < 120
results = dict(Flight=check_pcm('Flight', len(rail)), Pilot=check_pcm('Pilot', len(pilot)),
               Turn=check_pcm('Turn', len(turn)), wakeSeconds=[crest(x, 'wake') for x in (rail, pilot)])
if "--device" in sys.argv:
    results["Device"] = check_pcm('Device')
    assert abs(results['Device']['seconds']-results['Pilot']['seconds']) < .85
    log = (root / 'Live.log').read_text(encoding='utf-8', errors='replace')
    assert 'DreamSFX=1 original=0' in log and log.count('active=4') > 40
    assert 'FalconMix device capture invalid' not in log
report = json.dumps(results, indent=2)
print(report)
(root / 'Results.json').write_text(report + '\n', encoding='utf-8')
