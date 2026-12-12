"""From this directory: python3 run.py /path/to/engine (Linux, Release build)."""
import csv, random, statistics as st, subprocess as sp, sys, pathlib
root=pathlib.Path(sys.argv[1]).resolve()
sp.run(["g++","-O3","-DNDEBUG","-std=c++11","-pthread","-I",root/"Final_Project_P4","measure.cpp",root/"build/libmc_pricing.a","-o","measure"],check=True)
jobs=[(c,w,4096) for c in ("call","asian") for w in (1,2,4,8,16)]
jobs += [("call",8,b) for b in (128,512,1024,2048,8192,16384)]
def run(job):
    c,w,b=job
    return list(map(float,sp.check_output(["./measure",str(w),str(b),c],text=True).strip().split(",")))
rng=random.Random(2026)
runs={job:[] for job in jobs}
refs={}
for c in ("call","asian"): run((c,4,4096))
with open("runs.csv","w",newline="") as f:
    out=csv.writer(f)
    out.writerow("contract,workers,batch,round,seconds,price,se,max_rss_kib".split(","))
    for rep in range(1,8):
        rng.shuffle(jobs)
        for job in jobs:
            c,w,b=job
            t,p,s,r=run(job)
            assert refs.setdefault((c,b),(p,s))==(p,s)
            out.writerow([*job,rep,t,p,s,int(r)])
            f.flush()
            runs[job].append(t)
with open("summary.csv","w",newline="") as f:
    out=csv.writer(f)
    out.writerow("contract,workers,batch,median,min,max,speedup,efficiency,paths_per_s".split(","))
    for job,t in sorted(runs.items()):
        c,w,b=job
        m=st.median(t)
        speed=st.median(runs[c,1,4096])/m if b==4096 else None
        out.writerow([*job,m,min(t),max(t),speed,speed/w if speed else None,100000/m])
