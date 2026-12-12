"""Linux-only supplemental high-water RSS readings for each CLI process."""
from pathlib import Path
import subprocess as sp, csv,sys
engine=Path(sys.argv[1]).resolve()/"build/mc"
with open("memory.csv","w") as f:
    w=csv.writer(f)
    w.writerow(["contract","workers","repeat","peak_rss_kib"])
    for rep in range(1,4):
        for name in ("european-call","asian-put"):
            for n in [1,4,16]:
                p=sp.Popen([engine,"price","--option",name,"--workers",str(n)],stdout=sp.DEVNULL)
                status=Path("/proc")/str(p.pid)/"status"
                high=0
                while p.poll() is None:
                    try:
                        text=status.read_text()
                        if "VmHWM:" in text:
                            high=max(high,int(text.split("VmHWM:")[1].split()[0]))
                        p.wait(timeout=.01)
                    except sp.TimeoutExpired: pass
                    except (FileNotFoundError,ProcessLookupError): break
                assert p.wait()==0 and high>0
                w.writerow([name,n,rep,high])
