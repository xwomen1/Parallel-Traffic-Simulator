#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
#include <omp.h>
#include "kernel_source.h"
#ifdef HAS_CL
#include <CL/cl.h>
#endif
#ifdef HAS_GUI
#include <raylib.h>
#include <rlgl.h>
#endif
using namespace std;
struct Point{float x,y;};struct Node{Point p;int signal;};struct Edge{int u,v,rank,start,len;string name;};struct Area{int kind;vector<Point> p;};
struct CSR{vector<int> off,idx;CSR(){}CSR(const vector<vector<int>>& v){off.push_back(0);for(auto& a:v){idx.insert(idx.end(),a.begin(),a.end());off.push_back((int)idx.size());}if(idx.empty())idx.push_back(0);}};
uint32_t mix(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
struct Map{string source;vector<Node> nodes;vector<Edge> edges;vector<Area> areas;vector<Point> pos;vector<int> edgeOf,axis,endnode,signal;CSR dest,src,in;float minx=1e20f,miny=1e20f,maxx=-1e20f,maxy=-1e20f;
Map(string file){ifstream f(file);string magic;int nn,ne,na;if(!(f>>magic>>source>>nn>>ne>>na)||magic!="MAP5"||nn<1||ne<1||nn>1000000||ne>2000000||na<0||na>100000)throw runtime_error("Invalid map: "+file);nodes.resize(nn);edges.resize(ne);for(auto& n:nodes){if(!(f>>n.p.x>>n.p.y>>n.signal))throw runtime_error("Invalid node");if(!isfinite(n.p.x)||!isfinite(n.p.y)||abs(n.p.x)>1e7f||abs(n.p.y)>1e7f)throw runtime_error("Invalid node coordinates");minx=min(minx,n.p.x);miny=min(miny,n.p.y);maxx=max(maxx,n.p.x);maxy=max(maxy,n.p.y);signal.push_back(n.signal);}vector<vector<int>> outs(nn),ins(nn);for(int k=0;k<ne;k++){auto& e=edges[k];if(!(f>>e.u>>e.v>>e.rank>>quoted(e.name))||e.u<0||e.u>=nn||e.v<0||e.v>=nn)throw runtime_error("Invalid edge");auto p=nodes[e.u].p,q=nodes[e.v].p;float dx=q.x-p.x,dy=q.y-p.y,d=hypot(dx,dy);if(!isfinite(d)||d<.01f||e.rank<1||e.rank>3)throw runtime_error("Invalid road geometry");e.start=(int)pos.size();e.len=max(1,(int)ceil(d/8));if((long long)e.start+e.len>10000000)throw runtime_error("Map too large");outs[e.u].push_back(k);for(int j=0;j<e.len;j++){float t=(j+.5f)/e.len,offset=1.5f/max(d,.1f);pos.push_back({p.x+dx*t-dy*offset,p.y+dy*t+dx*offset});edgeOf.push_back(k);axis.push_back(abs(dy)>abs(dx));endnode.push_back(j==e.len-1?e.v:-1);}for(int j=max(0,e.len-8);j<e.len;j++)ins[e.v].push_back(e.start+j);}
vector<vector<int>> dd(pos.size()),ss(pos.size());for(auto&e:edges)for(int j=0;j<e.len;j++){int i=e.start+j;if(j+1<e.len)dd[i].push_back(i+1);else{for(int k:outs[e.v])if(edges[k].v!=e.u)dd[i].push_back(edges[k].start);if(dd[i].empty())for(int k:outs[e.v])dd[i].push_back(edges[k].start);}for(int d:dd[i])ss[d].push_back(i);}for(auto&v:ss)sort(v.begin(),v.end());dest=CSR(dd);src=CSR(ss);in=CSR(ins);
for(int i=0;i<na;i++){Area a;int n;if(!(f>>a.kind>>n)||n<0||n>1000000)throw runtime_error("Invalid area");a.p.resize(n);for(auto& p:a.p)if(!(f>>p.x>>p.y))throw runtime_error("Invalid area point");for(auto p:a.p)if(!isfinite(p.x)||!isfinite(p.y)||abs(p.x)>1e7f||abs(p.y)>1e7f)throw runtime_error("Invalid polygon coordinates");areas.push_back(move(a));}}
};
struct State{const Map& m;vector<int>a,b,phase,age,prop,moves;int tick=0,vehicles=0;State(const Map& map,int density):m(map),a(m.pos.size()),b(a.size()),phase(m.nodes.size()),age(phase.size()),prop(a.size()),moves(a.size()){mt19937 rng(42);for(int&v:a)if(int(rng()%100)<density)v=++vehicles;}
void step(bool par,bool adaptive){int nn=(int)phase.size(),n=(int)a.size();
#pragma omp parallel for if(par) schedule(static)
for(int j=0;j<nn;j++){if(!m.signal[j])continue;int q[2]={};for(int k=m.in.off[j];k<m.in.off[j+1];k++){int i=m.in.idx[k];q[m.axis[i]]+=a[i]!=0;}int p=phase[j],t=++age[j];if(t>=(adaptive?50:30)||(adaptive&&t>=10&&q[1-p]-q[p]>1)){phase[j]=1-p;age[j]=0;}}
#pragma omp parallel for if(par) schedule(static)
for(int i=0;i<n;i++){int d=-1,v=a[i],j=m.endnode[i];if(v&&(j<0||!m.signal[j]||phase[j]==m.axis[i])){int count=m.dest.off[i+1]-m.dest.off[i];if(count){int k=mix(uint32_t(v)^uint32_t(tick)/20u)%count;int z=m.dest.idx[m.dest.off[i]+k];if(!a[z])d=z;}}prop[i]=d;}
#pragma omp parallel for if(par) schedule(static)
for(int i=0;i<n;i++){int winner=-1;for(int k=m.src.off[i];k<m.src.off[i+1];k++){int s=m.src.idx[k];if(prop[s]==i){winner=s;break;}}int d=prop[i];bool leave=d>=0;if(leave)for(int k=m.src.off[d];k<m.src.off[d+1]&&m.src.idx[k]<i;k++)if(prop[m.src.idx[k]]==d){leave=false;break;}b[i]=winner>=0?a[winner]:(leave?0:a[i]);moves[i]+=leave;}a.swap(b);tick++;}
uint64_t hash(){uint64_t h=1469598103934665603ULL;for(auto p:{&a,&phase,&age,&moves})for(int v:*p){h^=uint32_t(v);h*=1099511628211ULL;}return h;}
};
#ifdef HAS_CL
struct GPU{cl_context ctx{};cl_command_queue q{};cl_program p{};cl_kernel kl{},kp{},kc{};vector<cl_mem> buffers;vector<cl_event> events;cl_mem a,b,io,ic,ax,sg,ph,ag,doo,di,en,pr,so,si,mv;size_t local;int n,nn;double kernel=0;string name;
static void check(cl_int e){if(e)throw runtime_error("OpenCL error "+to_string(e));}cl_mem buf(const vector<int>&v){cl_int e;auto m=clCreateBuffer(ctx,CL_MEM_READ_WRITE|CL_MEM_COPY_HOST_PTR,v.size()*sizeof(int),(void*)v.data(),&e);check(e);buffers.push_back(m);return m;}template<class T>void arg(cl_kernel k,int i,T v){check(clSetKernelArg(k,i,sizeof(v),&v));}
GPU(State&s,string vendor,int wg):local(wg),n((int)s.a.size()),nn((int)s.phase.size()){try{cl_uint np=0;check(clGetPlatformIDs(0,nullptr,&np));vector<cl_platform_id> ps(np);check(clGetPlatformIDs(np,ps.data(),nullptr));cl_device_id d=nullptr;for(auto pl:ps){cl_uint nd=0;if(clGetDeviceIDs(pl,CL_DEVICE_TYPE_GPU,0,nullptr,&nd))continue;vector<cl_device_id>ds(nd);check(clGetDeviceIDs(pl,CL_DEVICE_TYPE_GPU,nd,ds.data(),nullptr));for(auto z:ds){char v[512]={},nm[512]={};check(clGetDeviceInfo(z,CL_DEVICE_VENDOR,sizeof(v),v,nullptr));check(clGetDeviceInfo(z,CL_DEVICE_NAME,sizeof(nm),nm,nullptr));if(!d&&string(v).find(vendor)!=string::npos){d=z;name=nm;}}}if(!d)throw runtime_error("GPU not found: "+vendor);cl_int e;ctx=clCreateContext(nullptr,1,&d,nullptr,nullptr,&e);check(e);q=clCreateCommandQueue(ctx,d,CL_QUEUE_PROFILING_ENABLE,&e);check(e);const char* text=kernel_source;p=clCreateProgramWithSource(ctx,1,&text,nullptr,&e);check(e);e=clBuildProgram(p,1,&d,"-cl-std=CL1.2",nullptr,nullptr);if(e){size_t z=0;clGetProgramBuildInfo(p,d,CL_PROGRAM_BUILD_LOG,0,nullptr,&z);string log(z,' ');clGetProgramBuildInfo(p,d,CL_PROGRAM_BUILD_LOG,z,log.data(),nullptr);throw runtime_error(log);}kl=clCreateKernel(p,"lights",&e);check(e);kp=clCreateKernel(p,"propose",&e);check(e);kc=clCreateKernel(p,"commit",&e);check(e);for(auto k:{kl,kp,kc}){size_t maxwg=0;check(clGetKernelWorkGroupInfo(k,d,CL_KERNEL_WORK_GROUP_SIZE,sizeof(maxwg),&maxwg,nullptr));if(local>maxwg)throw runtime_error("Workgroup exceeds kernel limit");}auto&m=s.m;a=buf(s.a);b=buf(s.b);io=buf(m.in.off);ic=buf(m.in.idx);ax=buf(m.axis);sg=buf(m.signal);ph=buf(s.phase);ag=buf(s.age);doo=buf(m.dest.off);di=buf(m.dest.idx);en=buf(m.endnode);pr=buf(s.prop);so=buf(m.src.off);si=buf(m.src.idx);mv=buf(s.moves);}catch(...){cleanup();throw;}}
void launch(cl_kernel k,size_t size){size_t global=local?(size+local-1)/local*local:size;cl_event e{};check(clEnqueueNDRangeKernel(q,k,1,nullptr,&global,local?&local:nullptr,0,nullptr,&e));events.push_back(e);}void flush(){check(clFinish(q));for(auto&e:events){cl_ulong x=0,y=0;check(clGetEventProfilingInfo(e,CL_PROFILING_COMMAND_START,sizeof(x),&x,nullptr));check(clGetEventProfilingInfo(e,CL_PROFILING_COMMAND_END,sizeof(y),&y,nullptr));kernel+=(y-x)*1e-6;clReleaseEvent(e);e=nullptr;}events.clear();}
void step(State&s,bool adaptive){arg(kl,0,a);arg(kl,1,io);arg(kl,2,ic);arg(kl,3,ax);arg(kl,4,sg);arg(kl,5,ph);arg(kl,6,ag);arg(kl,7,int(adaptive));arg(kl,8,nn);launch(kl,nn);arg(kp,0,a);arg(kp,1,doo);arg(kp,2,di);arg(kp,3,en);arg(kp,4,ax);arg(kp,5,sg);arg(kp,6,ph);arg(kp,7,pr);arg(kp,8,s.tick);arg(kp,9,n);launch(kp,n);arg(kc,0,a);arg(kc,1,b);arg(kc,2,so);arg(kc,3,si);arg(kc,4,pr);arg(kc,5,mv);arg(kc,6,n);launch(kc,n);swap(a,b);s.tick++;if(events.size()>=192)flush();}
void read(cl_mem m,vector<int>&v){check(clEnqueueReadBuffer(q,m,CL_TRUE,0,v.size()*sizeof(int),v.data(),0,nullptr,nullptr));}void snapshot(State&s){read(a,s.a);read(ph,s.phase);read(ag,s.age);read(mv,s.moves);flush();}void cleanup(){if(q)clFinish(q);for(auto e:events)if(e)clReleaseEvent(e);for(auto m:buffers)clReleaseMemObject(m);for(auto k:{kl,kp,kc})if(k)clReleaseKernel(k);if(p)clReleaseProgram(p);if(q)clReleaseCommandQueue(q);if(ctx)clReleaseContext(ctx);}~GPU(){cleanup();}};
#endif
struct Run{State s;string mode;bool adaptive;double ms=0;int threads,wg;
#ifdef HAS_CL
unique_ptr<GPU>gpu;
#endif
Run(const Map&m,string b,bool ad,int density,int th,int w):s(m,density),mode(b),adaptive(ad),threads(th),wg(w){omp_set_dynamic(0);omp_set_num_threads(th);if(b!="seq"&&b!="omp"){
#ifdef HAS_CL
gpu=make_unique<GPU>(s,b=="intel"?"Intel":"NVIDIA",w);
#else
throw runtime_error("OpenCL unavailable");
#endif
}}
void batch(int count){auto t=chrono::steady_clock::now();for(int i=0;i<count;i++){
#ifdef HAS_CL
if(gpu){gpu->step(s,adaptive);continue;}
#endif
s.step(mode=="omp",adaptive);}
#ifdef HAS_CL
if(gpu)gpu->snapshot(s);
#endif
ms+=chrono::duration<double,milli>(chrono::steady_clock::now()-t).count();}double kernel(){
#ifdef HAS_CL
if(gpu)return gpu->kernel;
#endif
return 0;}long long moved(){return accumulate(s.moves.begin(),s.moves.end(),0LL);}int count(){return count_if(s.a.begin(),s.a.end(),[](int x){return x!=0;});}};
#ifdef HAS_GUI
#include "dashboard.h"
#endif
int main(int argc,char**argv){try{if(argc==1){
#ifdef HAS_GUI
Map m("hanoi.map");return gui(m);
#else
throw runtime_error("Use --bench MAP seq|omp|cl|intel fixed|adaptive density ticks threads wg");
#endif
}string cmd=argv[1];if(cmd=="--gui"&&argc==3){
#ifdef HAS_GUI
Map m(argv[2]);return gui(m);
#else
throw runtime_error("GUI disabled");
#endif
}if(cmd!="--bench"||argc!=9)throw runtime_error("Usage: --bench MAP seq|omp|cl|intel fixed|adaptive density ticks threads wg");Map m(argv[2]);string mode=argv[3],policy=argv[4];int density=stoi(argv[5]),ticks=stoi(argv[6]),threads=stoi(argv[7]),wg=stoi(argv[8]);
if((mode!="seq"&&mode!="omp"&&mode!="cl"&&mode!="intel")||(policy!="fixed"&&policy!="adaptive")||density<1||density>90||ticks<1||ticks>1000000||threads<1||threads>128||wg<0)throw runtime_error("Invalid options");Run r(m,mode,policy=="adaptive",density,threads,wg);r.batch(ticks);cout<<mode<<','<<policy<<','<<density<<','<<ticks<<','<<threads<<','<<wg<<','<<m.pos.size()<<','<<r.s.vehicles<<','<<r.count()<<','<<r.moved()<<','<<r.s.hash()<<','<<r.ms<<','<<r.kernel()<<'\n';return r.count()==r.s.vehicles?0:2;}catch(const exception&e){cerr<<e.what()<<'\n';return 1;}}
