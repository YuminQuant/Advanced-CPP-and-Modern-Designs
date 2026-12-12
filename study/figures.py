"""Run with Python 3.10+ in the study directory to redraw the published SVGs."""
import csv, math
from pathlib import Path
from html import escape
OUT=Path("figures")
OUT.mkdir(exist_ok=True)
P,G,T,M,D,L="#60418c","#ae6520","#12776f","#595b70","#24263b","#dedce5"
def read(file):
    def parse(v):
        try: return float(v)
        except ValueError: return v
    return [{k:parse(v) for k,v in r.items()} for r in csv.DictReader(open(file))]
def txt(x,y,t,color=M,anchor="middle",size=15,weight=450):
    art.append(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" font-weight="{weight}" fill="{color}" text-anchor="{anchor}">{escape(str(t))}</text>')
def line(x,y,x2,y2,col=L,w=1,dash=""):
    art.append(f'<path d="M{x:.1f} {y:.1f}L{x2:.1f} {y2:.1f}" stroke="{col}" stroke-width="{w}" stroke-dasharray="{dash or "none"}"/>')
def dot(x,y,col,r=4,fill="white"):
    art.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r}" fill="{fill}" stroke="{col}" stroke-width="2"/>')
def poly(data,col,w=3,dash="",fill="none"):
    xy=" ".join(f"{x:.2f},{y:.2f}" for x,y in data)
    art.append(f'<polyline points="{xy}" fill="{fill}" stroke="{col}" stroke-width="{w}" stroke-linejoin="round" stroke-linecap="round" stroke-dasharray="{dash or "none"}"/>')
def save(name,title,width=540,height=330):
    svg=f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" role="img" aria-labelledby="title"><title id="title">{escape(title)}</title><g font-family="system-ui, sans-serif">\n'+"\n".join(art)+'</g></svg>\n'
    (OUT/(name+".svg")).write_text(svg)
    art.clear()
art=[]
def scale(lo,hi,a,b,lg):
    f=math.log if lg else float
    return lambda v:a+(b-a)*(f(v)-f(lo))/(f(hi)-f(lo))
def axes(xlim,ylim,xt,yt,xlab,legend,lx=False,ly=False):
    global X,Y
    X=scale(*xlim,65,510,lx)
    Y=scale(*ylim,267,48,ly)
    for v in yt:
        n,label=v if isinstance(v,tuple) else (v,v)
        line(65,Y(n),510,Y(n),M if n==0 else L)
        txt(55,Y(n)+5,label,M,"end")
    for v in xt:
        n,label=v if isinstance(v,tuple) else (v,v)
        line(X(n),267,X(n),272,M)
        txt(X(n),291,label)
    txt(288,320,xlab,D,size=16,weight=550)
    for x,label,c,dash in legend:
        line(x,20,x+24,20,c,3,dash)
        txt(x+31,25,label,D,"start",15,550)
def series(data,c,w=3,dash="",r=4):
    pts=[(X(x),Y(y)) for x,y in data]
    poly(pts,c,w,dash)
    if r:
        for x,y in pts: dot(x,y,c,r)
def interval(x,a,b,c):
    line(X(x),Y(a),X(x),Y(b),c,1.6)
    for y in a,b: line(X(x)-5,Y(y),X(x)+5,Y(y),c,1.6)
samples=read("convergence/summary.csv")
xt=[(1e3,"1k"),(1e4,"10k"),(1e5,"100k"),(1e6,"1m")]
axes((1e3,1e6),(9.3,11.35),xt,[9.5,10,10.5,11],"Paths · log scale",[(63,"Estimate ± 1.96 SE",P,""),(308,"Black–Scholes",G,"6 4")],True)
poly([(X(r["paths"]),Y(r["example_upper"])) for r in samples]+[(X(r["paths"]),Y(r["example_lower"])) for r in samples[::-1]],"none",fill="#e9e2f5")
for r in samples: interval(r["paths"],r["example_lower"],r["example_upper"],P)
line(65,Y(10.45058357),510,Y(10.45058357),G,2,"6 4")
series([(r["paths"],r["example_price"]) for r in samples],P)
save("intervals","European call estimates and pointwise 95% intervals")
ticks=[.01,.02,.05,.1,.2,.5]
axes((1e3,1e6),(.01,.6),xt,ticks,"Paths · log scale",[(64,"RMSE",P,""),(206,"Mean SE at 1k × √(1k / N)",G,"6 4")],True,True)
series([(r["paths"],r["rmse"]) for r in samples],P)
series([(r["paths"],samples[0]["mean_se"]*math.sqrt(1000/r["paths"])) for r in samples],G,2,"6 4",0)
save("rmse","Root mean squared pricing error across 64 seeds, log scales")
axes((.09,80),(.01,.6),[.1,1,10,60],ticks,"Median runtime (ms) · log scale",[(64,"RMSE",T,"")],True,True)
series([(1000*r["median_seconds"],r["rmse"]) for r in samples],T)
for i,tag in [(0,"1k paths"),(4,"100k"),(6,"1m")]:
    r=samples[i]; txt(X(1000*r["median_seconds"])+(13 if i==0 else -15),Y(r["rmse"])+5,tag,D,"start" if i==0 else "end")
save("cost","Single-worker European call error versus runtime, log scales")
schemes=read("schemes/schemes.csv")
groups=[("euler",P),("milstein",G),("predictor-corrector",T)]
legend=[(54,"Euler",P,""),(172,"Milstein",G,""),(310,"Predictor–corrector",T,"5 4")]
steps=[4,16,64,256,(1024,"1,024")]
axes((4,1024),(.0009,2),steps,[.001,.01,.1,1],"Time steps · log scale",legend,True,True)
for key,c in groups:
    series([(r["steps"],r["terminal_rmse"]) for r in schemes if r["scheme"]==key],c,2.5,"5 4" if c==T else "",6 if c==P else 2 if c==T else 4)
save("strong","Terminal spot RMSE against exact GBM on matched paths, log scales")
axes((4,1024),(-.12,.045),steps,[-.12,-.08,-.04,0,.04],"Time steps · log scale",legend,True)
for key,c in groups:
    series([(r["steps"],r["call_bias"]) for r in schemes if r["scheme"]==key],c,2.5,"5 4" if c==T else "",3)
save("bias","Mean discounted call payoff difference from exact GBM")
bar=read("path/barrier.csv")
axes((100,160),(0,11),[100,110,120,130,140,150,160],[0,2,4,6,8,10],"Upper barrier",[(64,"Knock-in",P,""),(274,"Knock-out",G,"")])
for k,c in [("in_call",P),("out_call",G)]:
    series([(r["barrier"],r[k]) for r in bar if r["steps"]==500],c)
save("levels","Call prices by barrier with 500 monitoring intervals")
axes((1,500),(1,3.2),[1,2,4,20,100,500],[1,1.5,2,2.5,3],"Monitoring intervals · log scale",[(63,"Knock-out call at a barrier of 120",P,"")],True)
series([(r["steps"],r["out_call"]) for r in bar if r["barrier"]==120],P)
for r in bar:
    if r["barrier"]==120 and r["steps"] in (4,500):
        txt(X(r["steps"])-5,Y(r["out_call"])-14,f'{r["out_call"]:.3f}',P,"end",16,650)
save("monitoring","Discrete up-and-out call prices by observation schedule")
perf=read("perf/summary.csv")
def get(c):
    return [r for r in perf if r["contract"]==c and r["batch"]==4096]
workers=[1,2,4,8,16]
dual=[(58,"European call",P,""),(243,"Asian put",T,"6 4")]
axes((1,16),(0,16),workers,[0,4,8,12,16],"Workers",dual+[(414,"Ideal",G,"3 5")])
line(X(1),Y(1),X(16),Y(16),G,2,"3 5")
for name,col in [("call",P),("asian",T)]:
    series([(r["workers"],r["speedup"]) for r in get(name)],col,3,"" if col==P else "6 4",6 if col==P else 2)
save("speedup","Speedup relative to a single worker")
axes((1,16),(68,102),workers,[(y,f"{y}%") for y in [70,80,90,100]],"Workers",dual)
for name,col in [("call",P),("asian",T)]:
    series([(r["workers"],r["efficiency"]*100) for r in get(name)],col,3,"" if col==P else "6 4",6 if col==P else 2)
save("efficiency","Parallel efficiency by worker count")
axes((1,16),(0,600),workers,[0,150,300,450,600],"Workers",dual)
for name,col in [("call",P),("asian",T)]:
    series([(r["workers"],r["paths_per_s"]/1000) for r in get(name)],col,3,"" if col==P else "6 4",4)
save("throughput","Thousands of paths per second")
batch=[r for r in perf if r["workers"]==8 and r["contract"]=="call"]
axes((128,16384),(240,410),[128,512,(2048,"2,048"),(8192,"8,192"),(16384,"16,384")],[250,300,350,400],"Paths per batch · log scale",[(60,"Median",P,""),(218,"Min to max · 7 runs",M,"")],True)
for r in batch: interval(r["batch"],r["min"]*1000,r["max"]*1000,M)
series([(r["batch"],r["median"]*1000) for r in batch],P)
save("batch","Eight-worker European call runtime in milliseconds")
# Observations on a selected path.
example=read("path/example.csv")
X=scale(0,1,40,530,False)
Y=scale(96,130,284,34,False)
for v in [100,110,120,130]:
    line(40,Y(v),530,Y(v),G if v==120 else L,1.8 if v==120 else 1,"6 4" if v==120 else "")
    txt(32,Y(v)+5,v,M,"end",14)
pts=[(X(r["time"]),Y(r["spot"])) for r in example]
art.append('<defs><linearGradient id="wash" x2="0" y2="1"><stop stop-color="#9976c4" stop-opacity=".32"/><stop offset="1" stop-color="#9976c4" stop-opacity=".01"/></linearGradient></defs>')
poly(pts+[(530,284),(40,284)],"none",fill="url(#wash)")
poly(pts,P,2)
for r in example:
    if r["quarterly"]:
        x,y=X(r["time"]),Y(r["spot"])
        line(x,y+6,x,284,M,1,"2 4")
        dot(x,y,P,5)
        txt(x,304,["Start","Q1","Q2","Q3","Q4"][int(r["time"]*4)])
h=next(r for r in example if r["spot"]>=120)
x,y=X(h["time"]),Y(h["spot"])
line(x-55,59,x,y,G,1.5)
dot(x,y,G,5,G)
txt(x-60,61,"First hit",G,"end",16,650)
txt(525,Y(120)-9,"Barrier",G,"end",15,650)
save("crossing","Path 13 crosses 120 between quarterly observations",560,320)
# The compact cover uses the same medians as the detailed study.
txt(24,30,"Pricing time (s)",D,"start",20,650)
for x,label,col in [(315,"European call",P),(534,"Asian put",T)]:
    line(x,23,x+20,23,col,6)
    txt(x+29,29,label,D,"start",17,550)
for i,w in enumerate(workers):
    y=70+i*51
    txt(24,y+4,str(w)+(" worker" if w==1 else " workers"),M,"start",16)
    for c,offset,col in [("call",-10,P),("asian",9,T)]:
        v=get(c)[i]["median"]; z=140+203*v
        line(140,y+offset,z,y+offset,col,11)
        txt(z+10,y+offset+5,f"{v:.3f}",D,"start",15)
save("cover","One to sixteen workers, median of seven runs",730,325)
