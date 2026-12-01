import pathlib as P,zipfile,hashlib,shutil,io,pandas as pd,re
import sys
base=P.Path(sys.argv[1]).resolve(); out=P.Path(sys.argv[2]).resolve(); out.mkdir(parents=True,exist_ok=True)
for d in ['phases','tables']: (out/d).mkdir(exist_ok=True)
logs=[]; phases={}
for i in range(1,13):
 p=next(base.glob(f'MLWA_December2026_phase{i}_*.zip')); z=zipfile.ZipFile(p); assert z.testzip() is None; phases[i]=z
 count=0
 if 'SHA256SUMS.txt' in z.namelist():
  for l in z.read('SHA256SUMS.txt').decode().splitlines():
   if not l.strip():continue
   h,n=l.split(maxsplit=1); n=n.lstrip('*').removeprefix('./'); assert hashlib.sha256(z.read(n)).hexdigest()==h,(i,n); count+=1
 logs.append(f'Phase {i}: CRC OK; internal SHA-256 entries verified: {count}; original archive retained.')
 shutil.copy2(p,out/'phases'/p.name)
def read(i,n):return pd.read_csv(io.BytesIO(phases[i].read(n)))
def save(d,n):d.to_csv(out/'tables'/n,index=False)
for n in ['historical_descriptive.csv','historical_contrasts.csv','confidence_pilot.csv']:save(read(1,n),n)
# Preserve both independently seeded and repeated campaigns, with phase identifiers.
a=read(7,'summary.csv').rename(columns={'n':'paired','vm05_median':'vm_median'}); a['phase']=7
b=read(8,'summary.csv'); b['phase']=8
v=pd.concat([a,b],ignore_index=True);v['speedup_vm_over_direct']=v.vm_median/v.direct_median;save(v,'vm05_comparison_all_conditions.csv')
a=read(9,'timing.csv'); a=a[a.dataset!='chess'].assign(phase=9);b=read(10,'timing.csv').assign(phase=10);a=pd.concat([a,b]);assert (a.status=='ok').all();assert (a.groupby(['dataset','support'])['hash'].nunique()==1).all();assert (a.groupby(['dataset','support','method']).size()==3).all();s=a.groupby(['phase','dataset','support','method']).agg(n=('mining_ms','size'),median_ms=('mining_ms','median'),min_ms=('mining_ms','min'),max_ms=('mining_ms','max'),rules=('rules','first')).reset_index();d=s[s.method=='direct'][['dataset','support','median_ms']].rename(columns={'median_ms':'direct_median_ms'});s=s.merge(d);s['factor_vs_direct']=s.median_ms/s.direct_median_ms;save(s,'ablation_balanced.csv')
a=read(4,'results.csv');assert (a.status=='ok').all();assert (a.groupby(['dataset','support'])['rule_hash'].nunique()==1).all();a['total_ms']=a.mining_wall_ms+a.post_ms;save(a.groupby(['dataset','support','method']).agg(n=('total_ms','size'),median_ms=('total_ms','median'),rules=('rule_count','first')).reset_index(),'external_global.csv')
a=read(10,'class_fpmax.csv');assert (a.status=='ok').all();assert (a.groupby(['dataset','support'])['digest'].nunique()==1).all();save(a.groupby(['dataset','support','method']).agg(n=('wall_ms','size'),median_ms=('wall_ms','median'),rules=('rules','first')).reset_index(),'external_class_fpmax.csv')
save(read(4,'digits_class_oracle.csv'),'digits_oracle.csv');save(read(2,'results.csv'),'sensitivity_full.csv')
(out/'audit.txt').write_text('\n'.join(logs)+'\nBalanced ablation: 72 successful rows, three per condition/method; hashes identical within each condition. Global external: 60 rows, matching digests. Class FPMax: 12 rows, matching digests. CSV and digest checks are not independent re-execution.\n')
print('\n'.join(logs));print(s.to_string(index=False))

for i in (11,12):
 (out/"tables"/f"phase{i}_summary.csv").write_bytes(phases[i].read("summary.csv"))
