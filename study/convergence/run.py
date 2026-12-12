"""From this directory: python3 run.py /path/to/engine"""
from math import sqrt,log,exp
import statistics as st, csv, subprocess, sys, pathlib, random
engine=pathlib.Path(sys.argv[1]).resolve()/"build/mc"
N=st.NormalDist().cdf
bs=100*(N(.35)-exp(-.05)*N(.15))
sizes=[1000,5000,10000,50000,100000,500000,1000000]
data={n:[] for n in sizes}
jobs=[(n,seed) for n in sizes for seed in range(12345,12409)]
random.Random(2026).shuffle(jobs)
with open("runs.csv","w",newline="") as f:
    out=csv.writer(f)
    out.writerow("paths,seed,price,se,absolute_error,relative_error,lower,upper,seconds".split(","))
    for n,seed in jobs:
        report=subprocess.check_output([engine,"price","--scheme","exact-gbm","--steps","1","--paths",str(n),"--seed",str(seed),"--workers","1"],text=True)
        p,se,t=[float(line.split(": ")[1]) for line in report.splitlines()[1:]]
        e=abs(p-bs)
        row=[n,seed,p,se,e,e/bs,p-1.96*se,p+1.96*se,t]
        out.writerow(row)
        data[n].append(row)
with open("summary.csv","w",newline="") as f:
    out=csv.writer(f)
    out.writerow("paths,example_price,example_se,example_lower,example_upper,rmse,mean_se,coverage,median_seconds".split(","))
    x,y=[],[]
    for n,rows in data.items():
        a=min(rows,key=lambda r:r[1])
        rmse=sqrt(st.mean(r[4]**2 for r in rows))
        x.append(log(n)); y.append(log(rmse))
        out.writerow([n,*a[2:4],*a[6:8],rmse,st.mean(r[3] for r in rows),st.mean(r[6]<=bs<=r[7] for r in rows),st.median(r[8] for r in rows)])
print("BS",bs,"log-log slope",st.linear_regression(x,y).slope)
