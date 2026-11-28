#pragma once
#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>
#include <array>
#include <vector>
#include <filesystem>
#include <string>
#include <iostream>
#include <random>
#include <cstdlib>

struct Audio {
 MIX_Mixer* mixer{};
 MIX_Track *music{}, *move{};
 std::array<MIX_Track*,8> effects{};
 std::array<MIX_Audio*,8> sounds{};
 std::mt19937 rng{std::random_device{}()};
 unsigned next=0;
 bool initialized=false, audioSubsystem=false;
 MIX_Audio* load(const std::string& name,bool decode){
  namespace fs=std::filesystem;
  std::vector<fs::path> roots;
  if(const char* p=std::getenv("GEMFALL_ASSET_DIR")) roots.emplace_back(p);
  roots.emplace_back(GEMFALL_SOURCE_DIR); roots.push_back(fs::current_path());
  if(const char* p=SDL_GetBasePath()) roots.emplace_back(p);
  for(const auto& root:roots) for(const auto& dir:{root,root/"assets",root/"assets"/"audio",root/"audio"}){
   auto path=dir/name; if(!fs::is_regular_file(path))continue;
   if(auto* a=MIX_LoadAudio(mixer,path.string().c_str(),decode))return a;
   std::cerr<<"Audio load failed: "<<path<<": "<<SDL_GetError()<<'\n';
  }
  std::cerr<<"Missing audio: "<<name<<'\n'; return nullptr;
 }
 MIX_Track* track(const std::string& name,float gain,bool decode){
  auto* a=load(name,decode);if(!a)return nullptr;
  auto* t=MIX_CreateTrack(mixer);
  if(t){if(!MIX_SetTrackAudio(t,a)){MIX_DestroyTrack(t);t=nullptr;}else MIX_SetTrackGain(t,gain);}
  MIX_DestroyAudio(a);return t;
 }
 void init(){
  if(!SDL_InitSubSystem(SDL_INIT_AUDIO)){std::cerr<<SDL_GetError()<<'\n';return;}
  audioSubsystem=true;
  if(!MIX_Init()){std::cerr<<SDL_GetError()<<'\n';return;}
  initialized=true;mixer=MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,nullptr);
  if(!mixer){std::cerr<<SDL_GetError()<<'\n';return;}
  music=track("morgan-ambient-dreamscape.mp3",.40f,false);
  move=track("diamond_move.mp3",.50f,true);
  for(int i=0;i<8;++i){sounds[i]=load("diamond_"+std::to_string(i+1)+".mp3",true);effects[i]=MIX_CreateTrack(mixer);if(effects[i])MIX_SetTrackGain(effects[i],.75f);}
  if(music){auto p=SDL_CreateProperties();if(p){SDL_SetNumberProperty(p,MIX_PROP_PLAY_LOOPS_NUMBER,-1);MIX_PlayTrack(music,p);SDL_DestroyProperties(p);}}
 }
 void playMove(){if(move)MIX_PlayTrack(move,0);}
 void playMatch(){
  if(!mixer)return;
  std::array<MIX_Audio*,8> available{};int n=0;for(auto* a:sounds)if(a)available[n++]=a;if(!n)return;
  auto* t=effects[next++%effects.size()];if(t){MIX_SetTrackAudio(t,available[std::uniform_int_distribution<int>(0,n-1)(rng)]);MIX_PlayTrack(t,0);}
 }
 void destroy(){if(mixer)MIX_DestroyMixer(mixer);for(auto* a:sounds)if(a)MIX_DestroyAudio(a);if(initialized)MIX_Quit();if(audioSubsystem)SDL_QuitSubSystem(SDL_INIT_AUDIO);}
};
