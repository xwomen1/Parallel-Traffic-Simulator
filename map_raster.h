// CPU rasterization of immutable map: independent of rlgl batching.
struct MapRaster {
 int w,h; float scale,ox,oy; vector<Color> pixels;
 MapRaster(int W,int H,float s,float x,float y):w(W),h(H),scale(s),ox(x),oy(y),pixels(size_t(W)*H,Color{246,243,235,255}){}
 Vector2 screen(Point p)const{return {(p.x-ox)*scale+20,(p.y-oy)*scale+20};}
 void span(int y,int x0,int x1,Color c){if(y<0||y>=h)return;x0=max(0,x0);x1=min(w-1,x1);if(x0<=x1)fill(pixels.begin()+size_t(y)*w+x0,pixels.begin()+size_t(y)*w+x1+1,c);}
 void disc(float x,float y,float r,Color c){for(int j=max(0,int(floor(y-r)));j<=min(h-1,int(ceil(y+r)));++j){float d=r*r-(j-y)*(j-y);if(d>=0){float a=sqrt(d);span(j,int(ceil(x-a)),int(floor(x+a)),c);}}}
 void line(Point a,Point b,float width,Color c){auto p=screen(a),q=screen(b);float dx=q.x-p.x,dy=q.y-p.y;float r=max(.75f,width*scale*.5f),lo=0,hi=1;auto clip=[&](float a,float b){if(abs(a)<1e-8f)return b>=0;float t=b/a;if(a<0)lo=max(lo,t);else hi=min(hi,t);return lo<=hi;};if(!clip(-dx,p.x+r)||!clip(dx,w-1+r-p.x)||!clip(-dy,p.y+r)||!clip(dy,h-1+r-p.y))return;int n=max(1,int(ceil(hypot(dx,dy)*(hi-lo))));for(int j=0;j<=n;j++){float t=lo+(hi-lo)*float(j)/n;disc(p.x+dx*t,p.y+dy*t,r,c);}}
 void area(const Area& a,Color c){if(a.p.size()<3)return;vector<Vector2> p;float lo=float(h),hi=0;for(auto v:a.p){auto s=screen(v);p.push_back(s);lo=min(lo,s.y);hi=max(hi,s.y);}vector<float> xs;for(int y=max(0,int(floor(lo)));y<=min(h-1,int(ceil(hi)));y++){xs.clear();float yy=y+.5f;for(size_t i=0,j=p.size()-1;i<p.size();j=i++){auto u=p[i],v=p[j];if((u.y>yy)!=(v.y>yy))xs.push_back(u.x+(yy-u.y)*(v.x-u.x)/(v.y-u.y));}sort(xs.begin(),xs.end());for(size_t i=1;i<xs.size();i+=2)span(y,int(ceil(xs[i-1])),int(floor(xs[i])),c);}}
};
