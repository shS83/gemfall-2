#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>

namespace crystal {
struct V {float x,y,z;};
inline V operator+(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline V operator-(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline V operator*(V a,float b){return {a.x*b,a.y*b,a.z*b};}
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline V norm(V a){return a*(1.f/std::sqrt(std::max(1.e-10f,dot(a,a))));}
struct Face{V a,b,c;};
inline const std::vector<Face>& mesh(){
 static const auto result=[]{
  constexpr int n=16;constexpr float pi=3.14159265359f;
  std::array<V,n> table{},crown{},girdle{},lower{};
  for(int i=0;i<n;++i){
   float a=2*pi*i/n,b=a+pi/n;
   table[i]={.48f*std::cos(b),.48f*std::sin(b),.66f};
   crown[i]={.79f*std::cos(a),.79f*std::sin(a),.40f};
   girdle[i]={std::cos(b),std::sin(b),0};
   lower[i]={.91f*std::cos(b),.91f*std::sin(b),-.14f};
  }
  std::vector<Face> f;
  auto add=[&](V a,V b,V c){if(dot(cross(b-a,c-a),a+b+c)<0)std::swap(b,c);f.push_back({a,b,c});};
  for(int i=0;i<n;++i){int j=(i+1)%n,k=(i+n-1)%n;
   add({0,0,.66f},table[i],table[j]);
   add(table[k],crown[i],table[i]);add(table[i],crown[i],crown[j]);
   add(crown[i],girdle[k],girdle[i]);add(crown[i],girdle[i],crown[j]);
   add(girdle[i],lower[i],lower[j]);add(girdle[i],lower[j],girdle[j]);
   add(lower[i],{0,0,-.85f},lower[j]);
  }
  return f;
 }();return result;
}
inline void append(std::vector<SDL_Vertex>& out,float x,float y,float radius,float time,int index,SDL_FColor base,float alpha){
 // Real 3D mesh, rotated in object space and perspective-projected onto SDL.
 // Convex mesh: front-face culling replaces a depth buffer within each gem.
 float ax=.19f+.15f*std::sin(time*.8f+index*.19f);
 float ay=.22f*std::sin(time*.65f+index*.31f);
 float az=.12f*std::sin(time*.43f+index*.11f);
 float sx=std::sin(ax),cx=std::cos(ax),sy=std::sin(ay),cy=std::cos(ay),sz=std::sin(az),cz=std::cos(az);
 auto rotate=[&](V p){V q{p.x,p.y*cx-p.z*sx,p.y*sx+p.z*cx};V t{q.x*cy+q.z*sy,q.y,-q.x*sy+q.z*cy};return V{t.x*cz-t.y*sz,t.x*sz+t.y*cz,t.z};};
 auto project=[&](V p){float k=3.8f/(3.8f-p.z);return SDL_FPoint{x+p.x*radius*k,y+p.y*radius*k};};
 V light=norm({-.55f,-.65f,1.f}),light2=norm({.8f,.3f,.6f});
 auto sat=[](float v){return std::clamp(v,0.f,1.f);};
 for(const auto& f:mesh()){
  V a=rotate(f.a),b=rotate(f.b),c=rotate(f.c),n=norm(cross(b-a,c-a));
  V mid=(a+b+c)*(1.f/3),view=norm(V{0,0,3.8f}-mid);
  float facing=dot(n,view);if(facing<=0)continue;
  float diffuse=std::max(0.f,dot(n,light));
  float spec=std::pow(std::max(0.f,dot(n,norm(light+view))),34.f);
  float spec2=std::pow(std::max(0.f,dot(n,norm(light2+view))),17.f);
  V reflection=n*(2*facing)-view;
  // Analytic environment: cool overhead strip, violet side light and dark floor.
  float strip=std::exp(-std::pow((reflection.y+.46f)*4.2f,2.f))*.48f;
  float fresnel=std::pow(1-sat(facing),3.f);
  float brightness=.24f+.77f*diffuse+.15f*std::max(0.f,dot(n,light2));
  float sparkle=.9f*spec+.32f*spec2;
  SDL_FColor color{sat(base.r*brightness+sparkle+strip*.30f+fresnel*.14f),sat(base.g*brightness+sparkle+strip*.47f+fresnel*.23f),sat(base.b*brightness+sparkle+strip*.69f+fresnel*.38f),alpha};
  out.push_back({project(a),color,{}});out.push_back({project(b),color,{}});out.push_back({project(c),color,{}});
 }
}
}
