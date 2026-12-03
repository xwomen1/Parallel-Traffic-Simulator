import argparse,csv,pathlib,statistics,subprocess
p=argparse.ArgumentParser();p.add_argument('--exe',required=True);p.add_argument('--map',required=True);p.add_argument('--copies',default='1,16,64,256,1024');p.add_argument('--threads',default='1,2,4,6,8,12');p.add_argument('--ticks',type=int,default=100);p.add_argument('--repeat',type=int,default=3);p.add_argument('--cpu-only',action='store_true');p.add_argument('--output',default='scaling.csv');a=p.parse_args()
exe=pathlib.Path(a.exe).resolve();out=pathlib.Path(a.output).resolve();out.parent.mkdir(parents=True,exist_ok=True)
lines=pathlib.Path(a.map).read_text(encoding='utf-8').splitlines();magic,source,nn,ne,na=lines[0].split();nn,ne,na=map(int,(nn,ne,na));assert magic=='MAP5';nodes=lines[1:1+nn];edges=lines[1+nn:1+nn+ne];xy=[list(map(float,l.split()[:2])) for l in nodes];dx=max(x[0] for x in xy)-min(x[0] for x in xy)+100;dy=max(x[1] for x in xy)-min(x[1] for x in xy)+100
fields='mode policy density ticks threads wg cells initial final moved checksum ms kernel_ms'.split();rows=[]
for copies in map(int,a.copies.split(',')):
 mp=out.parent/f'scale_{copies}.map';cols=max(1,int(copies**.5));
 with mp.open('w',encoding='utf-8') as f:
  f.write(f'MAP5 SYNTHETIC_SCALE {nn*copies} {ne*copies} 0\n')
  for i in range(copies):
   for l in nodes:
    x,y,s=l.split();f.write(f'{float(x)+(i%cols)*dx:.3f} {float(y)+(i//cols)*dy:.3f} {s}\n')
  for i in range(copies):
   for l in edges:
    u,v,rest=l.split(maxsplit=2);f.write(f'{int(u)+i*nn} {int(v)+i*nn} {rest}\n')
 configs=[('seq',1,0)]+[('omp',t,0) for t in map(int,a.threads.split(','))]
 if not a.cpu_only: configs += [('cl',1,w) for w in (32,64,128,256)]
 ref=None;base=None
 for mode,th,wg in configs:
  results=[]
  for rep in range(a.repeat+1):
   s=subprocess.check_output([str(exe),'--bench',str(mp),mode,'fixed','30',str(a.ticks),str(th),str(wg)],text=True).strip().splitlines()[-1];r=dict(zip(fields,s.split(',')));key=tuple(r[k] for k in ('initial','final','moved','checksum'));assert r['initial']==r['final'];ref=key if ref is None else ref;assert key==ref,(copies,mode,key,ref)
   if rep:results.append(r)
  ms=statistics.median(float(r['ms']) for r in results);km=statistics.median(float(r['kernel_ms']) for r in results)
  if mode=='seq':base=ms
  rows.append(dict(r,ms=ms,kernel_ms=km,copies=copies,speedup=base/ms,efficiency=base/ms/th if mode=='omp' else '',validation='PASS'));print(copies,mode,th,wg,round(ms,3),flush=True)
  with out.open('w',newline='',encoding='utf-8') as f:
   w=csv.DictWriter(f,fieldnames=fields+['copies','speedup','efficiency','validation']);w.writeheader();w.writerows(rows)
 mp.unlink()
