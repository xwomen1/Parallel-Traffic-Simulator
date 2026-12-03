#include <vector>
#include <algorithm>
#include <cmath>
#include <cassert>
#include <iostream>
using namespace std;
struct Color{unsigned char r,g,b,a;};struct Point{float x,y;};struct Vector2{float x,y;};struct Rectangle{float x,y,width,height;};struct Area{int kind;vector<Point>p;};void DrawRectanglePro(Rectangle,Vector2,float,Color){}
#include "map_raster.h"
int main(){MapRaster r(100,100,1,0,0);r.area({0,{{0,0},{40,0},{40,40},{0,40}}},{1,2,3,255});assert(r.pixels[30*100+30].r==1);r.line({0,0},{40,40},4,{9,8,7,255});assert(r.pixels[30*100+30].r==9);assert(r.pixels[30*100+55].r==1);assert(r.pixels[80*100+80].r==246);r.line({-100000,50},{100000,50},2,{7,8,9,255});assert(r.pixels[70*100+50].r==7);r.line({-100000,-100000},{-99999,-99999},2,{99,99,99,255});assert(r.pixels[70*100+50].r==7);cout<<"Raster geometry PASS\n";}
