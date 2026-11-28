#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <SDL3_image/SDL_image.h>
#include "board.hpp"
#include <cmath>
#include <string>
#include <fstream>
#include <filesystem>
#include <cstdlib>
#include <iostream>
#include <unordered_map>
#include <cstdint>
using namespace gf;
constexpr float W=1024,H=768,S=68,BX=240,BY=174;
constexpr float PI=3.14159265f;
struct RGB{float r,g,b;};
constexpr RGB palette[]={{.72f,.76f,.85f},{.66f,.18f,1},{1,.89f,.15f},{1,.48f,.08f},{1,.12f,.29f},{.18f,.39f,1},{.12f,.93f,1},{.19f,1,.43f}};
struct Particle{float x,y,vx,vy,life,maxlife,size,angle,spin;int type;};
struct Drop{int index;float from;};
enum class Phase{Begin,Idle,Swap,Undo,Pop,Fall,Over};
struct Game{
 SDL_Window* win{};SDL_Renderer* ren{};TTF_Font* font{};std::mt19937 rng{std::random_device{}()};
 std::unordered_map<std::string,SDL_Texture*> textcache;
 Board b{};Mask marked{};std::vector<Particle> particles;std::vector<Drop> drops;
 Phase phase=Phase::Begin;int cursor=0,selected=-1,a=-1,z=-1,score=0,best=0,chain=0;float timer=30,elapsed=0,phaseTime=0,shake=0;bool running=true,full=false;
 std::filesystem::path save;
 SDL_Texture* boardArt{};
 SDL_Texture* logoArt{};
 SDL_Texture* loadArt(const char* name){
  std::filesystem::path base=SDL_GetBasePath()?SDL_GetBasePath():".";
  for(const auto& dir: {std::filesystem::path("."),std::filesystem::path("assets"),base,base/"assets",base.parent_path(),base.parent_path()/"assets",std::filesystem::path(GEMFALL_SOURCE_DIR),std::filesystem::path(GEMFALL_SOURCE_DIR)/"assets"}){
   auto path=dir/name; if(std::filesystem::exists(path)){if(auto* t=IMG_LoadTexture(ren,path.string().c_str())){SDL_SetTextureScaleMode(t,SDL_SCALEMODE_LINEAR);return t;}std::cerr<<path<<": "<<SDL_GetError()<<"\n";}
  }return nullptr;
 }
 float rnd(){return float(rng()%10000)/10000.f;}
 void color(RGB c,float alpha=1){SDL_SetRenderDrawColorFloat(ren,c.r,c.g,c.b,alpha);}
 void rect(float x,float y,float w,float h,RGB c,float alpha=1){color(c,alpha);SDL_FRect r{x,y,w,h};SDL_RenderFillRect(ren,&r);}
 void outline(float x,float y,float w,float h,RGB c,float alpha=1){color(c,alpha);SDL_FRect r{x,y,w,h};SDL_RenderRect(ren,&r);}
 void triangle(SDL_FPoint a,SDL_FPoint b,SDL_FPoint c,RGB col,float alpha=1){
  SDL_FColor v{col.r,col.g,col.b,alpha};SDL_Vertex verts[]={{a,v,{}},{b,v,{}},{c,v,{}}};SDL_RenderGeometry(ren,nullptr,verts,3,nullptr,0);
 }
 void text(const std::string& str,float x,float y,float size,RGB c={1,1,1},bool center=false){
  if(!font||str.empty())return;
  auto it=textcache.find(str);SDL_Texture* t=nullptr;
  if(it==textcache.end()){
   if(textcache.size()>160){for(auto& [k,v]:textcache)SDL_DestroyTexture(v);textcache.clear();}
   SDL_Surface* surf=TTF_RenderText_Blended(font,str.c_str(),str.size(),SDL_Color{255,255,255,255});
   if(!surf)return;t=SDL_CreateTextureFromSurface(ren,surf);SDL_DestroySurface(surf);if(!t)return;textcache.emplace(str,t);
  }else t=it->second;
  float tw,th;SDL_GetTextureSize(t,&tw,&th);float w=tw*size/th;
  SDL_SetTextureColorModFloat(t,c.r,c.g,c.b);SDL_FRect dst{x-(center?w/2:0),y,w,size};SDL_RenderTexture(ren,t,nullptr,&dst);
 }
 void gem(int t,float x,float y,float scale=1,float alpha=1){
  if(t<0)return;RGB c=palette[t];float r=25*scale;
  SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_ADD);
  for(int k=4;k>0;--k){float q=r+k*3;triangle({x,y-q},{x+q,y},{x,y+q},c,.025f*alpha);triangle({x,y-q},{x,y+q},{x-q,y},c,.025f*alpha);}
  SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
  SDL_FPoint top{x,y-r},right{x+r,y},bottom{x,y+r},left{x-r,y},mid{x-4*scale,y-5*scale};
  auto shade=[&](float f){return RGB{std::min(1.f,c.r*f),std::min(1.f,c.g*f),std::min(1.f,c.b*f)};};
  triangle(top,right,mid,shade(1.15f),alpha);triangle(right,bottom,mid,shade(.55f),alpha);
  triangle(bottom,left,mid,shade(.82f),alpha);triangle(left,top,mid,shade(1.5f),alpha);
  triangle({x-9*scale,y-12*scale},{x,y-19*scale},{x+4*scale,y-8*scale},{1,1,1},.75f*alpha);
  color(shade(1.4f),alpha);SDL_FPoint points[]={top,right,bottom,left,top};SDL_RenderLines(ren,points,5);
 }
 float gx(int i){return BX+(i%N+.5f)*S;}float gy(int i){return BY+(i/N+.5f)*S;}
 void burst(int i){int t=b[i];for(int k=0;k<65;++k){float ang=rnd()*2*PI,v=45+rnd()*310,l=.25f+rnd()*.8f;particles.push_back({gx(i),gy(i),std::cos(ang)*v,std::sin(ang)*v,l,l,2+rnd()*5,ang,(rnd()-.5f)*14,t});}}
 void state(Phase p){phase=p;phaseTime=0;}
 void start(){b=fresh(rng);particles.clear();drops.clear();marked={};cursor=0;selected=a=z=-1;score=chain=0;timer=30;shake=0;state(Phase::Begin);}
 void finish(){best=std::max(best,score);std::ofstream(save)<<best;selected=-1;state(Phase::Over);}
 void check(){marked=matches(b);if(any(marked)){++chain;for(int i=0;i<N*N;++i)if(marked[i]){burst(i);score+=chain;}shake=std::min(7.f,2.f+chain);state(Phase::Pop);}else{if(!has_move(b))b=fresh(rng);chain=0;state(Phase::Idle);}}
 void collapse(){
  drops.clear();for(int x=0;x<N;++x){int write=N-1;for(int y=N-1;y>=0;--y){int i=y*N+x;if(marked[i])continue;int j=write*N+x;b[j]=b[i];if(write!=y)drops.push_back({j,gy(i)});--write;}
   int count=write+1;for(int y=write;y>=0;--y){int j=y*N+x;b[j]=int(rng()%Types);drops.push_back({j,gy(j)-count*S});}}
  marked={};state(Phase::Fall);
 }
 void select(){if(phase!=Phase::Idle)return;if(selected<0){selected=cursor;return;}if(selected==cursor){selected=-1;return;}if(!adjacent(selected,cursor)){selected=cursor;return;}a=selected;z=cursor;selected=-1;state(Phase::Swap);}
 void events(){SDL_Event e;while(SDL_PollEvent(&e)){if(e.type==SDL_EVENT_QUIT)running=false;
  if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat){auto k=e.key.key;if(k==SDLK_ESCAPE)running=false;if(k==SDLK_F11){if(SDL_SetWindowFullscreen(win,!full))full=!full;}
   if(phase==Phase::Over&&(k==SDLK_SPACE||k==SDLK_RETURN)){start();continue;}
   if(phase!=Phase::Idle)continue;
   if(k==SDLK_LEFT&&cursor%N>0)--cursor;if(k==SDLK_RIGHT&&cursor%N<N-1)++cursor;
   if(k==SDLK_UP&&cursor/N>0)cursor-=N;if(k==SDLK_DOWN&&cursor/N<N-1)cursor+=N;if(k==SDLK_SPACE||k==SDLK_RETURN)select();
  }
  if(e.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e.button.button==SDL_BUTTON_LEFT&&phase==Phase::Idle){float x,y;if(SDL_RenderCoordinatesFromWindow(ren,e.button.x,e.button.y,&x,&y)&&x>=BX&&y>=BY&&x<BX+N*S&&y<BY+N*S){cursor=int((y-BY)/S)*N+int((x-BX)/S);select();}}
 }}
 void update(float dt){elapsed+=dt;phaseTime+=dt;shake=std::max(0.f,shake-dt*20);
  for(auto& p:particles){p.life-=dt;p.x+=p.vx*dt;p.y+=p.vy*dt;p.vy+=280*dt;p.angle+=p.spin*dt;}
  std::erase_if(particles,[](auto& p){return p.life<=0;});
  if(phase==Phase::Begin){if(phaseTime>=1.1f)state(Phase::Idle);return;}
  if(phase==Phase::Over)return;
  timer=std::max(0.f,timer-dt);
  if(phase==Phase::Swap&&phaseTime>=.17f){bool ok=valid(b,a,z);std::swap(b[a],b[z]);if(ok)check();else state(Phase::Undo);}
  else if(phase==Phase::Undo&&phaseTime>=.17f){std::swap(b[a],b[z]);state(Phase::Idle);}
  else if(phase==Phase::Pop&&phaseTime>=.18f)collapse();
  else if(phase==Phase::Fall&&phaseTime>=.27f)check();
  if(timer<=0&&phase==Phase::Idle)finish();
 }
 void render(){
  color({.025f,.017f,.065f});SDL_RenderClear(ren);
  for(int i=0;i<96;++i){float x=float((i*137)%1024),y=std::fmod(float(i*83)+elapsed*(3+i%5),H);float a=.13f+.1f*std::sin(elapsed+i);rect(x,y,2,2,{.55f,.42f,1},a);}
  if(logoArt){float w,h;SDL_GetTextureSize(logoArt,&w,&h);float k=std::min(620.f/w,110.f/h);SDL_FRect dst{W/2-(w*k+64)/2,12,w*k,h*k};SDL_RenderTexture(ren,logoArt,nullptr,&dst);text("2",dst.x+dst.w+8,18,88,{.86f,.62f,1});}
  else text("G E M F A L L   2",W/2,24,62,{.86f,.62f,1},true);
  text("TIME",34,175,25,{.7f,.65f,.9f});text(std::to_string(int(std::ceil(timer))),34,210,48,{.4f,.9f,1});
  text("SCORE",34,300,25,{.7f,.65f,.9f});text(std::to_string(score),34,335,48);
  text("BEST",34,425,25,{.7f,.65f,.9f});text(std::to_string(best),34,460,34);
  rect(34,270,156,6,{.15f,.12f,.25f});rect(34,270,156*timer/30,6,{.3f,.8f,1});
  float off=std::sin(elapsed*100)*shake;
  if(boardArt){SDL_FRect dst{BX+off,BY,N*S,N*S};SDL_RenderTexture(ren,boardArt,nullptr,&dst);}
  else {
  rect(BX-9+off,BY-9,N*S+18,N*S+18,{.20f,.09f,.35f},.8f);
  for(int i=0;i<N*N;++i){float x=gx(i)+off,y=gy(i);rect(x-S/2+1,y-S/2+1,S-2,S-2,{.07f,.06f,.15f});outline(x-S/2+1,y-S/2+1,S-2,S-2,{.22f,.13f,.37f},.8f);}
  }
  for(int i=0;i<N*N;++i){float x=gx(i)+off,y=gy(i),scale=1,alpha=1;
   if((phase==Phase::Swap||phase==Phase::Undo)&&(i==a||i==z)){int j=i==a?z:a;float t=std::clamp(phaseTime/.17f,0.f,1.f);t=t*t*(3-2*t);x+=(gx(j)-gx(i))*t;y+=(gy(j)-gy(i))*t;}
   if(phase==Phase::Pop&&marked[i]){float t=std::clamp(phaseTime/.18f,0.f,1.f);scale=1+t*.3f;alpha=1-t;}
   if(phase==Phase::Fall){for(auto& d:drops)if(d.index==i){float t=std::clamp(phaseTime/.27f,0.f,1.f);y=d.from+(y-d.from)*t*t;break;}}
   if(y>=BY)gem(b[i],x,y,scale,alpha);
  }
  if(phase==Phase::Idle){outline(gx(cursor)-31,gy(cursor)-31,62,62,{1,1,1},.7f+.3f*std::sin(elapsed*8));if(selected>=0)outline(gx(selected)-29,gy(selected)-29,58,58,{1,.3f,.65f});}
  SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_ADD);
  for(auto& p:particles){float l=p.life/p.maxlife,q=p.size*l;triangle({p.x+std::cos(p.angle)*q,p.y+std::sin(p.angle)*q},{p.x-q,p.y+q},{p.x+q,p.y+q},palette[p.type],l);}
  SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
  if(chain>1)text("COMBO x"+std::to_string(chain),W/2,112,38,{1,.75f,.25f},true);
  text("ARROWS / SPACE  |  MOUSE  |  F11",W/2,730,20,{.65f,.6f,.85f},true);
  if(phase==Phase::Begin||phase==Phase::Over){rect(0,0,W,H,{.015f,.01f,.04f},.76f);if(phase==Phase::Begin)text("BEGIN",W/2,320,100,{.6f,.9f,1},true);else{text("TIME UP",W/2,210,84,{1,.4f,.7f},true);text("SCORE  "+std::to_string(score),W/2,330,50,{1,1,1},true);text("BEST  "+std::to_string(best),W/2,400,40,{.8f,.7f,1},true);text("SPACE / ENTER  -  NEW GAME",W/2,510,28,{1,1,1},true);}}
  SDL_RenderPresent(ren);
 }
};
int main(){
 if(!SDL_Init(SDL_INIT_VIDEO)){std::cerr<<SDL_GetError()<<'\n';return 1;}if(!TTF_Init()){std::cerr<<SDL_GetError()<<'\n';SDL_Quit();return 1;}
 Game g;
 if(!SDL_CreateWindowAndRenderer("Gemfall 2",1280,960,SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY,&g.win,&g.ren)){std::cerr<<SDL_GetError()<<'\n';TTF_Quit();SDL_Quit();return 1;}
 SDL_SetRenderLogicalPresentation(g.ren,int(W),int(H),SDL_LOGICAL_PRESENTATION_LETTERBOX);
 SDL_SetRenderDrawBlendMode(g.ren,SDL_BLENDMODE_BLEND);SDL_SetRenderVSync(g.ren,1);
 if(auto id=SDL_GetDisplayForWindow(g.win)){if(auto mode=SDL_GetCurrentDisplayMode(id)){float s=std::min(mode->w*.85f/W,mode->h*.85f/H);SDL_SetWindowSize(g.win,int(W*s),int(H*s));SDL_SetWindowPosition(g.win,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED);}}
 const char* custom=std::getenv("GEMFALL_FONT");
 for(auto path:{custom,"/usr/share/fonts/TTF/DejaVuSans-Bold.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf","/usr/share/fonts/TTF/LiberationSans-Bold.ttf"})if(path&&(g.font=TTF_OpenFont(path,96)))break;
 if(!g.font){std::cerr<<"No font found. Set GEMFALL_FONT to a TTF file.\n";SDL_DestroyRenderer(g.ren);SDL_DestroyWindow(g.win);TTF_Quit();SDL_Quit();return 1;}
 if(char* p=SDL_GetPrefPath("shS","Gemfall2")){g.save=std::filesystem::path(p)/"best.txt";SDL_free(p);}else g.save="best.txt";
 g.boardArt=g.loadArt("pelitausta_2.png");
 g.logoArt=g.loadArt("gemfall_logo.png");
 if(!g.boardArt)std::cerr<<"pelitausta_2.png not found; using fallback board.\n";
 std::ifstream(g.save)>>g.best;g.start();auto last=SDL_GetTicksNS();
 while(g.running){auto now=SDL_GetTicksNS();float dt=std::min(.05f,float(now-last)/1e9f);last=now;g.events();g.update(dt);g.render();}
 if(g.boardArt)SDL_DestroyTexture(g.boardArt);if(g.logoArt)SDL_DestroyTexture(g.logoArt);
 for(auto& [k,v]:g.textcache)SDL_DestroyTexture(v);TTF_CloseFont(g.font);SDL_DestroyRenderer(g.ren);SDL_DestroyWindow(g.win);TTF_Quit();SDL_Quit();
}
