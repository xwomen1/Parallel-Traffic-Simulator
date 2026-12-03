import argparse,json,math,pathlib,urllib.request,urllib.parse,time
P=pathlib.Path(__file__).resolve().parent
ap=argparse.ArgumentParser(); ap.add_argument('--bbox',default='21.005,105.815,21.055,105.875'); ap.add_argument('--json',type=pathlib.Path); ap.add_argument('--demo',action='store_true'); a=ap.parse_args()
S,W,N,E=map(float,a.bbox.split(',')); lat0=(S+N)/2; lon0=(W+E)/2
if not S<N or not W<E or N-S>.15 or E-W>.15: raise SystemExit('Choose a small valid bbox (south,west,north,east).')
def xy(p):return ((p['lon']-lon0)*111320*math.cos(math.radians(lat0)),(lat0-p['lat'])*111320)
if a.demo:
 # Synthetic curved graph, not Hanoi. Separate file, never replaces real data.
 nodes=[(0,0,1),(250,0,0),(500,100,1),(500,350,0),(200,450,1),(0,250,0),(250,250,1)]
 edges=[]
 for u,v in [(0,1),(1,2),(2,3),(3,4),(4,5),(5,0),(1,6),(6,4),(5,6),(6,3)]:edges.extend([(u,v,2,'Demo road'),(v,u,2,'Demo road')])
 areas=[]; dest=P/'demo.map'; source='DEMO'
else:
 bbox=a.bbox; query=f'''[out:json][timeout:120];(way["highway"~"^(motorway|trunk|primary|secondary|tertiary|unclassified|residential|living_street|motorway_link|trunk_link|primary_link|secondary_link|tertiary_link)$"]({bbox});node["highway"="traffic_signals"]({bbox});way["natural"="water"]({bbox});way["leisure"="park"]({bbox});way["waterway"="riverbank"]({bbox});way["building"]({bbox}););out geom;'''
 cache=P/'hanoi_osm.json'
 if a.json: data=json.loads(a.json.read_text(encoding='utf-8'))
 else:
  err=None
  for url in ['https://overpass-api.de/api/interpreter','https://overpass.kumi.systems/api/interpreter']:
   try:
    print('Downloading OSM:',url,flush=True); req=urllib.request.Request(url,data=urllib.parse.urlencode({'data':query}).encode(),headers={'User-Agent':'HanoiTrafficStudentProject/1.0'}); data=json.load(urllib.request.urlopen(req,timeout=180));
    if data.get('remark') or not data.get('elements'): raise ValueError(str(data.get('remark','empty response')))
    cache.write_text(json.dumps(data,ensure_ascii=False),encoding='utf-8'); break
   except Exception as e: err=e; print(e)
  else: raise SystemExit(f'OSM download failed: {err}. Retry or use --json with Overpass JSON.')
 if data.get('remark'): raise SystemExit(data['remark'])
 signals={x['id'] for x in data['elements'] if x['type']=='node' and x.get('tags',{}).get('highway')=='traffic_signals'}
 ids={}; nodes=[]; edges=[]; areas=[]; seen=set()
 def node(id,p):
  if id not in ids: ids[id]=len(nodes); nodes.append((*xy(p),int(id in signals)))
  return ids[id]
 for item in data['elements']:
  if item['type']!='way':continue
  t=item.get('tags',{}); g=item.get('geometry',[]); ns=item.get('nodes',[])
  if not g or len(g)!=len(ns):continue
  if 'highway' not in t:
   if ns[0]==ns[-1] and len(g)>=4 and all(p and math.isfinite(p['lat']) and math.isfinite(p['lon']) for p in g):areas.append((2 if 'building' in t else 1 if t.get('leisure')=='park' else 0,[xy(p) for p in g]))
   continue
  if t.get('access') in ('private','no') or t.get('motor_vehicle')=='no':continue
  h=t['highway']; rank=3 if h.startswith(('motorway','trunk','primary')) else 2 if h.startswith(('secondary','tertiary')) else 1
  name=t.get('name','').replace('\n',' ').replace('\r',' ').replace('"',"'").replace('\\','/')
  one=t.get('oneway','yes' if t.get('junction')=='roundabout' or h=='motorway' else 'no')
  for i in range(len(g)-1):
   p,q=g[i:i+2]
   if not p or not q:continue
   if not all(math.isfinite(z['lat']) and math.isfinite(z['lon']) for z in (p,q)):continue
   # Limit to segments with both endpoints in requested rectangle.
   if not all(S<=z['lat']<=N and W<=z['lon']<=E for z in (p,q)):continue
   u,v=node(ns[i],p),node(ns[i+1],q)
   if u==v or math.dist(nodes[u][:2],nodes[v][:2])<.1:continue
   for x,y in ([(v,u)] if one=='-1' else [(u,v)] if one in ('yes','1','true') else [(u,v),(v,u)]):
    if (x,y) not in seen:seen.add((x,y)); edges.append((x,y,rank,name))
 # Remove directed dead ends iteratively so no artificial permanent sink.
 from collections import deque
 out=[0]*len(nodes); incoming=[[] for _ in nodes]
 for u,v,_,_ in edges:out[u]+=1; incoming[v].append(u)
 queue=deque(i for i,n in enumerate(out) if n==0); dead=set(queue)
 while queue:
  v=queue.popleft()
  for u in incoming[v]:
   out[u]-=1
   if out[u]==0 and u not in dead:dead.add(u);queue.append(u)
 edges=[e for e in edges if e[0] not in dead and e[1] not in dead]
 if not edges:raise SystemExit('No usable roads in downloaded data')
 used=sorted({i for e in edges for i in e[:2]}); remap={v:i for i,v in enumerate(used)}; nodes=[nodes[i] for i in used];edges=[(remap[u],remap[v],r,n) for u,v,r,n in edges];dest=P/'hanoi.map';source='OSM'
with dest.open('w',encoding='utf-8',newline='\n') as f:
 print('MAP5',source,len(nodes),len(edges),len(areas),file=f)
 for x,y,s in nodes:print(f'{x:.3f} {y:.3f} {s}',file=f)
 for u,v,r,n in edges:print(f'{u} {v} {r} "{n}"',file=f)
 for kind,pts in areas:
  print(kind,len(pts),file=f)
  for x,y in pts:print(f'{x:.3f} {y:.3f}',file=f)
print(dest, len(nodes),'nodes',len(edges),'directed segments')
