"""Report the middle instrumented run and median uninstrumented time by contract."""
from collections import defaultdict
from csv import DictReader
from pathlib import Path
from statistics import median

groups = defaultdict(list)
with Path(__file__).with_name('stages.csv').open() as f:
    for row in DictReader(f):
        name = row.pop('contract')
        groups[name].append({k: float(v) for k,v in row.items()})

assert len(groups) == 2
for name, runs in groups.items():
    assert len(runs) == 5
    assert len(set((r['price'],r['standard_error']) for r in runs)) == 1
    row = sorted(runs, key=lambda r: r['total_seconds'])[2]
    total = row['total_seconds']
    baseline = median(r['baseline_seconds'] for r in runs)
    print(f"{name} repeat {row['repeat']:.0f}, instrumented {total:.6f} s, baseline median {baseline:.6f} s")
    for k in ('simulation_seconds', 'payoff_seconds', 'other_seconds'):
        print(f"{k} {row[k]:.6f} s ({100*row[k]/total:.3f}%)")
