import argparse,csv,pathlib,statistics,subprocess
p=pathlib.Path(__file__).resolve().parent
ap=argparse.ArgumentParser();ap.add_argument('--map',default='hanoi.map');ap.add_argument('--exe',default='build/Release/traffic.exe');ap.add_argument('--ticks',type=int,default=200);ap.add_argument('--repeat',type=int,default=3);ap.add_argument('--densities',default='10,30,60');ap.add_argument('--intel',action='store_true');ap.add_argument('--cpu-only',action='store_true');a=ap.parse_args()
if a.repeat<1:ap.error('repeat must be positive')
exe=(p/a.exe).resolve();mp=(p/a.map).resolve(); configs=[('seq',1,0)]+[('omp',x,0) for x in (1,2,4,6,8,12)]
if not a.cpu_only:configs += [('cl',1,x) for x in (32,64,128,256)]+([('intel',1,x) for x in (32,64,128)] if a.intel else [])
fields='mode policy density ticks threads wg cells initial final moved checksum ms kernel_ms'.split(); rows=[]
for policy in ('fixed','adaptive'):
 for den in map(int,a.densities.split(',')):
  ref=None;baseline=None
  for mode,th,wg in configs:
   results=[]
   for i in range(a.repeat+1): # first run is warm-up, not counted
    out=subprocess.check_output([str(exe),'--bench',str(mp),mode,policy,str(den),str(a.ticks),str(th),str(wg)],cwd=p,text=True).strip().splitlines()[-1]; r=dict(zip(fields,out.split(','))); assert r['initial']==r['final']; key=tuple(r[k] for k in ('initial','final','moved','checksum'))
    if ref is None:ref=key
    if key!=ref:raise SystemExit(f'VALIDATION FAILED {mode} {policy} {den}: {key} != {ref}')
    if i:results.append(r)
   ms=statistics.median(float(r['ms']) for r in results);km=statistics.median(float(r['kernel_ms']) for r in results)
   if mode=='seq':baseline=ms
   row=results[-1]|{'ms':ms,'kernel_ms':km,'speedup':baseline/ms if ms else 0,'efficiency':baseline/ms/th if mode=='omp' and ms else '', 'validation':'PASS'};rows.append(row);print(mode,policy,den,th,wg,round(ms,3),'ms PASS',flush=True)
   with (p/'benchmark.csv').open('w',newline='') as f:w=csv.DictWriter(f,fieldnames=fields+['speedup','efficiency','validation']);w.writeheader();w.writerows(rows)
print('All validation cases passed. benchmark.csv written.')
