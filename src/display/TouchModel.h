#pragma once
#include <cmath>
namespace LocalTouch {
struct Point {float x=0,y=0;};
struct Transform {
    float a[6]={};
    Point map(Point p) const {return {a[0]*p.x+a[1]*p.y+a[2],a[3]*p.x+a[4]*p.y+a[5]};}
    bool fit(const Point raw[3],const Point screen[3]) {
        const float x0=raw[0].x,x1=raw[1].x,x2=raw[2].x,y0=raw[0].y,y1=raw[1].y,y2=raw[2].y;
        const float det=x0*(y1-y2)+x1*(y2-y0)+x2*(y0-y1);
        if(!std::isfinite(det)||std::abs(det)<100000)return false;
        for(int axis=0;axis<2;++axis){
            const float p0=axis?screen[0].y:screen[0].x,p1=axis?screen[1].y:screen[1].x,p2=axis?screen[2].y:screen[2].x;
            const int i=axis*3;
            a[i]=(p0*(y1-y2)+p1*(y2-y0)+p2*(y0-y1))/det;
            a[i+1]=(p0*(x2-x1)+p1*(x0-x2)+p2*(x1-x0))/det;
            a[i+2]=(p0*(x1*y2-x2*y1)+p1*(x2*y0-x0*y2)+p2*(x0*y1-x1*y0))/det;
        }
        return valid();
    }
    bool valid() const {
        for(float value:a)if(!std::isfinite(value))return false;
        const float det=a[0]*a[4]-a[1]*a[3];return std::abs(det)>0.0001f && std::abs(det)<4;
    }
};
struct Rect {int x,y,w,h;bool contains(int px,int py)const{return px>=x&&px<x+w&&py>=y&&py<y+h;}};
}
