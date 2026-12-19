import csv
import statistics
import sys
from collections import defaultdict

metric='wall_ns' if '--wall' in sys.argv else 'cpu_ns'
for file in [x for x in sys.argv[1:] if x!='--wall']:
    print(file,metric)
    by=defaultdict(dict)
    with open(file) as fi:
        for r in csv.DictReader(fi):
            if r.get(metric):
                by[r['type'],int(r['size']),int(r['offset']),int(r['round'])][int(r['arm'])]=float(r[metric]),int(r['position'])
    for t,n,o in sorted({(t,n,o) for t,n,o,k in by}):
        groups=[g for (tt,nn,oo,k),g in by.items() if (t,n,o)==(tt,nn,oo) and len(g)==4]
        if not groups: continue
        m=lambda x: round(statistics.median(x),4) if x else None
        abs_=tuple(m([g[i][0] for g in groups]) for i in (0,1,2,3))
        paired=[g[1][0]/g[2][0] for g in groups]
        pf=[g[1][0]/g[2][0] for g in groups if g[1][1]<g[2][1]]
        lf=[g[1][0]/g[2][0] for g in groups if g[1][1]>g[2][1]]
        base=[g[1][0]/g[0][0] for g in groups]
        aa=[g[3][0]/g[2][0] for g in groups]
        print(t,n,o,len(groups),abs_,'P/B',m(base),'P/L',m(paired),'P-first',m(pf),'L-first',m(lf),'A/A',m(aa))
