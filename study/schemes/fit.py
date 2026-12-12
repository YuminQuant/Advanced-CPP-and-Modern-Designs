"""Summarize signed differences and strong orders with the Python standard library."""
from collections import defaultdict
from csv import DictReader
from math import isfinite, log
from pathlib import Path


def slope(rows):
    x = [log(float(r['steps'])) for r in rows]
    y = [log(float(r['terminal_rmse'])) for r in rows]
    mx, my = sum(x)/len(x), sum(y)/len(y)
    return sum((a-mx)*(b-my) for a,b in zip(x,y)) / sum((a-mx)**2 for a in x)


if __name__ == '__main__':
    groups = defaultdict(list)
    with Path(__file__).with_name('schemes.csv').open() as f:
        for row in DictReader(f):
            assert all(isfinite(float(v)) for k,v in row.items() if k != 'scheme')
            groups[row['scheme']].append(row)
    assert len(groups) == 4
    exact = groups.pop('exact-gbm')
    assert len(exact) == 9
    assert all(abs(float(r['call_price']) - float(exact[0]['call_price'])) < 1e-9
               for r in exact)
    for name, rows in groups.items():
        assert [int(r['steps']) for r in rows] == [2**j for j in range(2,11)]
        print(name, 'fitted strong order', round(-slope(rows), 5))
        print('steps  discounted call difference vs exact [95% pointwise interval]')
        for reference, row in zip(exact, rows):
            d = float(row['call_bias'])
            assert abs(float(row['call_price']) - float(reference['call_price']) - d) < 1e-9
            hw = 1.96 * float(row['paired_se'])
            print(f"{row['steps']:>5}  {d:+.7f} [{d-hw:+.7f}, {d+hw:+.7f}]")
