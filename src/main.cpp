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
#include <iomanip>
#include <vector>
using namespace gf;
constexpr float W=1024,H=768,ART_X=240,ART_Y=174,ART_SIZE=544;
constexpr float BOARD_INSET=0.10f;
constexpr float BX=ART_X+ART_SIZE*BOARD_INSET,BY=ART_Y+ART_SIZE*BOARD_INSET;
constexpr float S=ART_SIZE*(1-2*BOARD_INSET)/N;
constexpr float PI=3.14159265f;
struct RGB{float r,g,b;};
constexpr RGB palette[]={{.72f,.76f,.85f},{.66f,.18f,1},{1,.89f,.15f},{1,.48f,.08f},{1,.12f,.29f},{.18f,.39f,1},{.12f,.93f,1},{.19f,1,.43f}};
struct Particle{float x,y,vx,vy,life,maxlife,size,angle,spin;int type;};
struct Drop{int index;float from;};
struct Star{float x,y,r,brightness,phase,speed;};
struct Meteor{float x,y,vx,vy,life,maxlife;};
struct Smoke{float x,y,vx,vy,life,maxlife,r,phase;};
struct Flame{float x,y,life,maxlife,phase,emit;int type;};
struct Ember{float x,y,vx,vy,life,maxlife,r,phase;};
enum class Phase{Begin,Idle,Swap,Undo,Pop,Fall,NameEntry,Over};
struct Game{
 SDL_Window* win{};SDL_Renderer* ren{};TTF_Font* font{};std::mt19937 rng{std::random_device{}()};
 std::unordered_map<std::string,SDL_Texture*> textcache;
 Board b{};Mask marked{};std::vector<Particle> particles;std::vector<Drop> drops;
 Phase phase=Phase::Begin;int cursor=0,selected=-1,a=-1,z=-1,score=0,best=0,chain=0;float timer=60,elapsed=0,phaseTime=0,shake=0;bool running=true,full=false;
 std::filesystem::path save;
 std::vector<Star> stars;
 std::vector<Meteor> meteors;
 std::vector<Smoke> smoke;
 std::vector<Flame> flames;
 std::vector<Ember> embers;
 int level=1,levelScore=0;
 int goal() const {return 10+10*level;}
 static constexpr float roundTime=60.f;
 SDL_Texture* softGlow{};
 float meteorDelay=3.0f;
 std::vector<SDL_Vertex> fxVertices;
 void initEffects(){
  stars.reserve(300);particles.reserve(16000);smoke.reserve(2048);flames.reserve(256);
  fxVertices.reserve(100000);
  for(int i=0;i<300;++i)stars.push_back({rnd()*W,rnd()*H,.45f+rnd()*1.25f,.18f+rnd()*.65f,rnd()*2*PI,.4f+rnd()*2.2f});
  constexpr int n=128;
  SDL_Surface* surface=SDL_CreateSurface(n,n,SDL_PIXELFORMAT_RGBA32);
  if(!surface)return;
  if(SDL_LockSurface(surface)){
   for(int y=0;y<n;++y)for(int x=0;x<n;++x){
    float dx=(x+.5f-n/2.f)/(n/2.f),dy=(y+.5f-n/2.f)/(n/2.f);
    float d=std::sqrt(dx*dx+dy*dy),a=std::max(0.f,1-d);
    auto* p=static_cast<Uint8*>(surface->pixels)+y*surface->pitch+x*4;
    p[0]=p[1]=p[2]=255;p[3]=Uint8(255*a*a*a);
   }
   SDL_UnlockSurface(surface);
   softGlow=SDL_CreateTextureFromSurface(ren,surface);
   if(softGlow)SDL_SetTextureScaleMode(softGlow,SDL_SCALEMODE_LINEAR);
  }
  SDL_DestroySurface(surface);
 }
 void glow(float x,float y,float rx,float ry,RGB c,float alpha,SDL_BlendMode blend){
  if(!softGlow||alpha<=0)return;
  SDL_SetTextureBlendMode(softGlow,blend);
  SDL_SetTextureColorModFloat(softGlow,c.r,c.g,c.b);
  SDL_SetTextureAlphaModFloat(softGlow,std::clamp(alpha,0.f,1.f));
  SDL_FRect dst{x-rx,y-ry,rx*2,ry*2};SDL_RenderTexture(ren,softGlow,nullptr,&dst);
 }
 void batchTriangle(SDL_FPoint a,SDL_FPoint b,SDL_FPoint c,RGB rgb,float alpha){
  SDL_FColor v{rgb.r,rgb.g,rgb.b,std::clamp(alpha,0.f,1.f)};
  fxVertices.push_back({a,v,{}});fxVertices.push_back({b,v,{}});fxVertices.push_back({c,v,{}});
 }
 void flushFX(){if(!fxVertices.empty()){SDL_RenderGeometry(ren,nullptr,fxVertices.data(),int(fxVertices.size()),nullptr,0);fxVertices.clear();}}
 void updateEffects(float dt){
  meteorDelay-=dt;
  if(meteorDelay<=0){
   float speed=460+rnd()*320,l=.65f+rnd()*.45f;
   meteors.push_back({W*(.18f+rnd()*.8f),H*(.04f+rnd()*.40f),-speed,speed*.42f,l,l});
   meteorDelay=5+rnd()*10;
  }
  for(auto& m:meteors){m.x+=m.vx*dt;m.y+=m.vy*dt;m.life-=dt;}
  std::erase_if(meteors,[](const auto& m){return m.life<=0;});
  for(auto& p:smoke){p.life-=dt;p.x+=(p.vx+std::sin(elapsed*3+p.phase)*13)*dt;p.y+=p.vy*dt;p.vy-=12*dt;p.r+=13*dt;}
  std::erase_if(smoke,[](const auto& p){return p.life<=0;});
  for(auto& f:flames){
   f.life-=dt;f.emit+=dt*46;
   while(f.emit>=1 && f.life>0){
    f.emit-=1;
    if(embers.size()>=4096)continue;
    float angle=rnd()*2*PI,rad=std::sqrt(rnd())*S*.30f,l=.65f+rnd()*.65f;
    embers.push_back({f.x+std::cos(angle)*rad,f.y+std::sin(angle)*rad,(rnd()-.5f)*22,-24-rnd()*43,l,l,9+rnd()*9,rnd()*2*PI});
   }
  }
  for(auto& p:embers){
   p.life-=dt;p.x+=(p.vx+std::sin(elapsed*3+p.phase)*10)*dt;p.y+=p.vy*dt;p.vy-=8*dt;p.r+=7*dt;
   if(p.life<=0 && smoke.size()<2048){
    float l=1.4f+rnd()*1.1f;
    smoke.push_back({p.x,p.y,p.vx*.6f,p.vy*.65f,l,l,p.r,rnd()*2*PI});
   }
  }
  std::erase_if(embers,[](const auto& p){return p.life<=0;});
  std::erase_if(flames,[](const auto& f){return f.life<=0;});
 }
 void sky(){
  color({.007f,.006f,.018f});SDL_RenderClear(ren);
  glow(W*.73f,H*.24f,460,260,{.12f,.09f,.30f},.23f,SDL_BLENDMODE_ADD);
  glow(W*.28f,H*.80f,380,250,{.035f,.17f,.25f},.20f,SDL_BLENDMODE_ADD);
  for(const auto& s:stars){
   float wave=.70f+.30f*std::sin(elapsed*s.speed+s.phase);
   float a=s.brightness*wave;
   rect(s.x,s.y,s.r,s.r,{.76f,.83f,1},a);
   if(s.r>1.45f){glow(s.x,s.y,6,6,{.45f,.65f,1},a*.46f,SDL_BLENDMODE_ADD);}
  }
  for(const auto& m:meteors){
   float a=std::min(1.f,std::min((m.maxlife-m.life)*8,m.life*4));
   for(int i=0;i<20;++i){float u=i/20.f,v=(i+1)/20.f; color({.67f,.83f,1},a*(1-u)*(1-u));SDL_RenderLine(ren,m.x-m.vx*u*.20f,m.y-m.vy*u*.20f,m.x-m.vx*v*.20f,m.y-m.vy*v*.20f);}
   glow(m.x,m.y,13,13,{.65f,.85f,1},a,SDL_BLENDMODE_ADD);
   rect(m.x-1,m.y-1,2,2,{1,1,1},a);
  }
 }
 void drawEffects(){
  // Soft expanding smoke, drawn before the luminous fire and debris.
  for(const auto& p:smoke){
   float u=1-p.life/p.maxlife;
   float a=.30f*std::min(1.f,u*8)*(1-u)*(1-u);
   glow(p.x,p.y,p.r,p.r*.88f,{.39f,.42f,.48f},a,SDL_BLENDMODE_BLEND);
  }
  // Rounded ignition source, with soft edges and gradual fade.
  for(const auto& f:flames){
   float u=1-f.life/f.maxlife;
   float a=std::min(1.f,u*12)*(1-u)*(1-u);
   float r=S*.43f;
   glow(f.x,f.y,r*1.65f,r*1.65f,{1,.16f,.015f},a*.55f,SDL_BLENDMODE_ADD);
   glow(f.x,f.y-3,r,r,{1,.48f,.05f},a*.85f,SDL_BLENDMODE_ADD);
   glow(f.x,f.y-4,r*.65f,r*.65f,{1,.91f,.52f},a*.85f,SDL_BLENDMODE_ADD);
  }
  for(const auto& p:embers){
   float u=1-p.life/p.maxlife;
   float a=std::min(1.f,u*9)*(1-u);
   RGB hot{1.f,.25f+.65f*(1-u),.035f+.36f*(1-u)};
   // Cool continuously from luminous orange to transparent gray.
   glow(p.x,p.y,p.r,p.r*1.35f,hot,a*.55f*(1-u),SDL_BLENDMODE_ADD);
   glow(p.x,p.y,p.r*1.12f,p.r*1.25f,{.42f,.39f,.39f},a*u*.28f,SDL_BLENDMODE_BLEND);
  }
  SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
  for(const auto& p:particles){
   float l=p.life/p.maxlife,q=p.size*(.45f+.55f*l);
   float cs=std::cos(p.angle),sn=std::sin(p.angle);
   auto pt=[&](float x,float y){return SDL_FPoint{p.x+(x*cs-y*sn)*q,p.y+(x*sn+y*cs)*q};};
   RGB c=palette[p.type];
   batchTriangle(pt(0,-1.5f),pt(-.8f,.55f),pt(.8f,.8f),c,l);
   batchTriangle(pt(0,-1.5f),pt(.8f,.8f),pt(.13f,.22f),{.95f,.97f,1},l*.8f);
  }
  flushFX();
 }

 struct Record {std::string name; int points;};
 std::vector<Record> records;
 std::string playerName;
 void sortRecords(){std::stable_sort(records.begin(),records.end(),[](const auto& a,const auto& b){return a.points>b.points;});if(records.size()>10)records.resize(10);if(!records.empty())best=std::max(best,records.front().points);}
 void loadRecords(){std::ifstream in(save.parent_path()/"highscores.txt");Record rec;while(in>>std::quoted(rec.name)>>rec.points){if(!rec.name.empty()&&rec.points>=0)records.push_back(rec);}sortRecords();}
 void submitName(){if(playerName.empty())return;records.push_back({playerName,score});sortRecords();std::ofstream out(save.parent_path()/"highscores.txt");for(const auto& rec:records)out<<std::quoted(rec.name)<<' '<<rec.points<<'\n';if(!out)std::cerr<<"Could not save highscores\n";SDL_StopTextInput(win);state(Phase::Over);}
 void eraseName(){if(playerName.empty())return;auto i=playerName.size()-1;while(i>0&&(static_cast<unsigned char>(playerName[i])&0xc0)==0x80)--i;playerName.resize(i);}
 SDL_Texture* boardArt{};
 SDL_Texture* logoArt{};
 SDL_Texture* loadArt(const char* name){
  namespace fs=std::filesystem;
  std::vector<fs::path> roots;
  if(const char* p=std::getenv("GEMFALL_ASSET_DIR"))roots.emplace_back(p);
  roots.emplace_back(GEMFALL_SOURCE_DIR);roots.push_back(fs::current_path());
  if(const char* p=SDL_GetBasePath()){auto dir=fs::path(p).lexically_normal();if(dir.filename().empty())dir=dir.parent_path();for(int i=0;i<5&&!dir.empty();++i){roots.push_back(dir);auto parent=dir.parent_path();if(parent==dir)break;dir=parent;}}
  for(const auto& root:roots)for(const auto& dir:{root,root/"assets"}){
   auto path=fs::absolute(dir/name).lexically_normal();std::cerr<<"[assets] trying "<<path<<'\n';
   if(!fs::is_regular_file(path))continue;
   if(auto* t=IMG_LoadTexture(ren,path.string().c_str())){SDL_SetTextureScaleMode(t,SDL_SCALEMODE_LINEAR);SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);float w=0,h=0;SDL_GetTextureSize(t,&w,&h);std::cerr<<"[assets] loaded "<<path<<" ("<<w<<" x "<<h<<")\n";return t;}
   std::cerr<<"[assets] PNG load failed: "<<SDL_GetError()<<'\n';
  }
  std::cerr<<"[assets] ERROR: "<<name<<" not loaded. Set GEMFALL_ASSET_DIR.\n";return nullptr;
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
  if(t<0)return;RGB c=palette[t];float r=S*.37f*scale;
  SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_ADD);
  for(int k=3;k>0;--k){float q=r+k*2;for(int i=0;i<16;++i){float a=2*PI*i/16,b=2*PI*(i+1)/16;triangle({x,y},{x+q*std::cos(a),y+q*std::sin(a)},{x+q*std::cos(b),y+q*std::sin(b)},c,.025f*alpha);}}
  SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
  auto shade=[&](float f){return RGB{std::min(1.f,c.r*f),std::min(1.f,c.g*f),std::min(1.f,c.b*f)};};
  constexpr int facets=16;
  SDL_FPoint outer[facets],inner[facets];
  for(int i=0;i<facets;++i){float a=2*PI*i/facets-PI/2;outer[i]={x+std::cos(a)*r,y+std::sin(a)*r};inner[i]={x+std::cos(a)*r*.60f,y+std::sin(a)*r*.60f};}
  for(int i=0;i<facets;++i){int j=(i+1)%facets;float a=2*PI*(i+.5f)/facets-PI/2;float light=.83f+.42f*std::cos(a+2.25f);float f=light*(i%2?.83f:1.15f);
   triangle(outer[i],outer[j],inner[j],shade(f),alpha);
   triangle(outer[i],inner[j],inner[i],shade(f*.83f),alpha);
   triangle(inner[i],inner[j],{x,y},shade(.95f+.22f*std::cos(a+2.25f)),alpha);
  }
  // Cool reflected light and a white specular glint on the polished crown.
  triangle({x-r*.48f,y-r*.30f},{x+r*.05f,y-r*.55f},{x+r*.38f,y-r*.30f},{.75f,.91f,1},.38f*alpha);
  triangle({x-r*.45f,y-r*.33f},{x-r*.15f,y-r*.47f},{x-r*.24f,y-r*.20f},{1,1,1},.85f*alpha);
  triangle({x-r*.35f,y+r*.42f},{x+r*.40f,y+r*.38f},{x+r*.10f,y+r*.56f},{.22f,.72f,1},.25f*alpha);
  color(shade(1.35f),alpha);SDL_FPoint rim[facets+1];for(int i=0;i<facets;++i)rim[i]=outer[i];rim[facets]=outer[0];SDL_RenderLines(ren,rim,facets+1);
 }
 float gx(int i){return BX+(i%N+.5f)*S;}float gy(int i){return BY+(i/N+.5f)*S;}
 void burst(int i){
  int t=b[i];float x=gx(i),y=gy(i);
  if(flames.size()<256)flames.push_back({x,y,1.05f,1.05f,rnd()*2*PI,0,t});
  for(int k=0;k<180&&particles.size()<16000;++k){
   float ang=rnd()*2*PI,v=90+rnd()*410,l=.45f+rnd()*.95f;
   particles.push_back({x,y,std::cos(ang)*v,std::sin(ang)*v-45,l,l,1+rnd()*4.5f,ang,(rnd()-.5f)*24,t});
  }

 }
 void state(Phase p){phase=p;phaseTime=0;}
 void start(){b=fresh(rng);particles.clear();smoke.clear();flames.clear();embers.clear();drops.clear();marked={};cursor=0;selected=a=z=-1;score=chain=levelScore=0;level=1;timer=roundTime;shake=0;state(Phase::Begin);}
 void finish(){best=std::max(best,score);std::ofstream(save)<<best;selected=-1;playerName.clear();if(score>0&&(records.size()<10||score>records.back().points)){state(Phase::NameEntry);SDL_StartTextInput(win);}else state(Phase::Over);}
 void check(){marked=matches(b);if(any(marked)){++chain;for(int i=0;i<N*N;++i)if(marked[i]){burst(i);score+=chain;levelScore+=chain;}shake=std::min(7.f,2.f+chain);state(Phase::Pop);}else{if(!has_move(b))b=fresh(rng);chain=0;state(Phase::Idle);}}
 void collapse(){
  drops.clear();for(int x=0;x<N;++x){int write=N-1;for(int y=N-1;y>=0;--y){int i=y*N+x;if(marked[i])continue;int j=write*N+x;b[j]=b[i];if(write!=y)drops.push_back({j,gy(i)});--write;}
   int count=write+1;for(int y=write;y>=0;--y){int j=y*N+x;b[j]=int(rng()%Types);drops.push_back({j,gy(j)-count*S});}}
  marked={};state(Phase::Fall);
 }
 void select(){if(phase!=Phase::Idle)return;if(selected<0){selected=cursor;return;}if(selected==cursor){selected=-1;return;}if(!adjacent(selected,cursor)){selected=cursor;return;}a=selected;z=cursor;selected=-1;state(Phase::Swap);}
 void events(){SDL_Event e;while(SDL_PollEvent(&e)){if(e.type==SDL_EVENT_QUIT)running=false;
  if(e.type==SDL_EVENT_TEXT_INPUT&&phase==Phase::NameEntry){std::string next=e.text.text;if(playerName.size()+next.size()<=40)playerName+=next;continue;}
  if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat){auto k=e.key.key;if(k==SDLK_ESCAPE)running=false;if(k==SDLK_F11){if(SDL_SetWindowFullscreen(win,!full))full=!full;}
   if(phase==Phase::NameEntry){if(k==SDLK_BACKSPACE)eraseName();else if(k==SDLK_RETURN)submitName();continue;}
   if(phase==Phase::Over&&(k==SDLK_SPACE||k==SDLK_RETURN)){start();continue;}
   if(phase!=Phase::Idle)continue;
   if(k==SDLK_LEFT&&cursor%N>0)--cursor;if(k==SDLK_RIGHT&&cursor%N<N-1)++cursor;
   if(k==SDLK_UP&&cursor/N>0)cursor-=N;if(k==SDLK_DOWN&&cursor/N<N-1)cursor+=N;if(k==SDLK_SPACE||k==SDLK_RETURN)select();
  }
  if(e.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e.button.button==SDL_BUTTON_LEFT&&phase==Phase::Idle){float x,y;if(SDL_RenderCoordinatesFromWindow(ren,e.button.x,e.button.y,&x,&y)&&x>=BX&&y>=BY&&x<BX+N*S&&y<BY+N*S){cursor=int((y-BY)/S)*N+int((x-BX)/S);select();}}
 }}
 void update(float dt){elapsed+=dt;phaseTime+=dt;shake=std::max(0.f,shake-dt*20);updateEffects(dt);
  for(auto& p:particles){p.life-=dt;p.x+=p.vx*dt;p.y+=p.vy*dt;p.vy+=280*dt;p.angle+=p.spin*dt;}
  std::erase_if(particles,[](auto& p){return p.life<=0;});
  if(phase==Phase::Begin){if(phaseTime>=1.1f)state(Phase::Idle);return;}
  if(phase==Phase::Over||phase==Phase::NameEntry)return;
  timer=std::max(0.f,timer-dt);
  if(phase==Phase::Swap&&phaseTime>=.17f){bool ok=valid(b,a,z);std::swap(b[a],b[z]);if(ok)check();else state(Phase::Undo);}
  else if(phase==Phase::Undo&&phaseTime>=.17f){std::swap(b[a],b[z]);state(Phase::Idle);}
  else if(phase==Phase::Pop&&phaseTime>=.18f)collapse();
  else if(phase==Phase::Fall&&phaseTime>=.27f)check();
  if(phase==Phase::Idle){
   if(levelScore>=goal()){
    ++level;levelScore=0;timer=roundTime;selected=-1;chain=0;
    state(Phase::Begin);
   }else if(timer<=0)finish();
  }
 }
 void render(){
  sky();
  if(logoArt){float w,h;SDL_GetTextureSize(logoArt,&w,&h);float k=std::min(780.f/w,130.f/h);SDL_FRect dst{(W-w*k)/2,8,w*k,h*k};SDL_RenderTexture(ren,logoArt,nullptr,&dst);}
  else text("G E M F A L L   2",W/2,24,62,{.86f,.62f,1},true);
  text("TIME",34,175,25,{.7f,.65f,.9f});text(std::to_string(int(std::ceil(timer))),34,210,48,{.4f,.9f,1});
  text("SCORE",34,300,25,{.7f,.65f,.9f});text(std::to_string(score),34,335,48);
  text("BEST",34,425,25,{.7f,.65f,.9f});text(std::to_string(best),34,460,34);
  text("LEVEL",34,535,25,{.7f,.65f,.9f});text(std::to_string(level),34,567,36,{1,.77f,.35f});
  text("TARGET",34,620,23,{.7f,.65f,.9f});
  text(std::to_string(levelScore)+" / "+std::to_string(goal()),34,651,28,{.5f,.9f,1});
  rect(34,690,156,6,{.15f,.12f,.25f});rect(34,690,156*std::min(1.f,float(levelScore)/goal()),6,{.7f,.4f,1});
  rect(34,270,156,6,{.15f,.12f,.25f});rect(34,270,156*timer/roundTime,6,{.3f,.8f,1});
  float off=std::sin(elapsed*100)*shake;
  if(boardArt){SDL_FRect dst{ART_X+off,ART_Y,ART_SIZE,ART_SIZE};SDL_RenderTexture(ren,boardArt,nullptr,&dst);}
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
  if(phase==Phase::Idle){outline(gx(cursor)-S/2+3,gy(cursor)-S/2+3,S-6,S-6,{1,1,1},.7f+.3f*std::sin(elapsed*8));if(selected>=0)outline(gx(selected)-S/2+5,gy(selected)-S/2+5,S-10,S-10,{1,.3f,.65f});}
  drawEffects();
  if(chain>1)text("COMBO x"+std::to_string(chain),W/2,112,38,{1,.75f,.25f},true);
  text("ARROWS / SPACE  |  MOUSE  |  F11",W/2,730,20,{.65f,.6f,.85f},true);
  if(phase==Phase::Begin||phase==Phase::Over||phase==Phase::NameEntry){
   rect(0,0,W,H,{.015f,.01f,.04f},.88f);
   if(phase==Phase::Begin){
    text("LEVEL "+std::to_string(level),W/2,290,76,{.6f,.9f,1},true);
    text("TARGET: "+std::to_string(goal())+" POINTS",W/2,390,36,{1,.8f,.4f},true);
   }
   else if(phase==Phase::NameEntry){
    text("NEW HIGH SCORE!",W/2,140,64,{1,.75f,.3f},true);
    text("SCORE  "+std::to_string(score),W/2,245,48,{1,1,1},true);
    text("Enter your name",W/2,340,32,{.8f,.7f,1},true);
    rect(260,390,504,70,{.08f,.06f,.15f});outline(260,390,504,70,{.6f,.4f,1});
    text(playerName+"_",W/2,405,36,{1,1,1},true);
    text("ENTER  -  SAVE SCORE",W/2,510,25,{1,1,1},true);
   }else{
    text("HALL OF FAME",W/2,75,60,{.86f,.62f,1},true);
    text("YOUR SCORE: "+std::to_string(score),W/2,150,30,{1,.75f,.3f},true);
    for(int i=0;i<10;++i){float y=210+i*39;bool exists=i<int(records.size());text(std::to_string(i+1)+".",245,y,27,{.65f,.6f,.85f});text(exists?records[i].name:"---",310,y,27);text(exists?std::to_string(records[i].points):"---",720,y,27,{.5f,.9f,1});}
    text("SPACE / ENTER  -  NEW GAME",W/2,650,28,{1,1,1},true);
   }
  }
  SDL_RenderPresent(ren);
 }
};
int main(){
 if(!SDL_Init(SDL_INIT_VIDEO)){std::cerr<<SDL_GetError()<<'\n';return 1;}if(!TTF_Init()){std::cerr<<SDL_GetError()<<'\n';SDL_Quit();return 1;}
 std::cerr<<"Gemfall 2 v0.1.4 - Rising Fire\n";
 Game g;
 if(!SDL_CreateWindowAndRenderer("Gemfall 2",1280,960,SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY,&g.win,&g.ren)){std::cerr<<SDL_GetError()<<'\n';TTF_Quit();SDL_Quit();return 1;}
 SDL_SetRenderLogicalPresentation(g.ren,int(W),int(H),SDL_LOGICAL_PRESENTATION_LETTERBOX);
 SDL_SetRenderDrawBlendMode(g.ren,SDL_BLENDMODE_BLEND);SDL_SetRenderVSync(g.ren,1);
 if(auto id=SDL_GetDisplayForWindow(g.win)){if(auto mode=SDL_GetCurrentDisplayMode(id)){float s=std::min(mode->w*.85f/W,mode->h*.85f/H);SDL_SetWindowSize(g.win,int(W*s),int(H*s));SDL_SetWindowPosition(g.win,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED);}}
 const char* custom=std::getenv("GEMFALL_FONT");
 for(auto path:{custom,"/usr/share/fonts/TTF/DejaVuSans-Bold.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf","/usr/share/fonts/TTF/LiberationSans-Bold.ttf"})if(path&&(g.font=TTF_OpenFont(path,96)))break;
 if(!g.font){std::cerr<<"No font found. Set GEMFALL_FONT to a TTF file.\n";SDL_DestroyRenderer(g.ren);SDL_DestroyWindow(g.win);TTF_Quit();SDL_Quit();return 1;}
 if(char* p=SDL_GetPrefPath("shS","Gemfall2")){g.save=std::filesystem::path(p)/"best.txt";SDL_free(p);}else g.save="best.txt";
 g.initEffects();
 g.boardArt=g.loadArt("pelitausta_2.png");
 g.logoArt=g.loadArt("gemfall2_logo.png");
 if(!g.boardArt)std::cerr<<"pelitausta_2.png not found; using fallback board.\n";
 std::ifstream(g.save)>>g.best;g.loadRecords();g.start();auto last=SDL_GetTicksNS();
 while(g.running){auto now=SDL_GetTicksNS();float dt=std::min(.05f,float(now-last)/1e9f);last=now;g.events();g.update(dt);g.render();}
 if(g.softGlow)SDL_DestroyTexture(g.softGlow);
 if(g.boardArt)SDL_DestroyTexture(g.boardArt);if(g.logoArt)SDL_DestroyTexture(g.logoArt);
 for(auto& [k,v]:g.textcache)SDL_DestroyTexture(v);TTF_CloseFont(g.font);SDL_DestroyRenderer(g.ren);SDL_DestroyWindow(g.win);TTF_Quit();SDL_Quit();
}
