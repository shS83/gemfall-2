#pragma once
#include <array>
#include <vector>
#include <random>
#include <algorithm>
#include <utility>
namespace gf {
constexpr int N=8, Types=8;
constexpr int Rainbow=Types;
constexpr int Bomb=Types+1;
inline bool ordinary(int t){return t>=0 && t<Types;}
using Board=std::array<int,N*N>;
using Mask=std::array<bool,N*N>;
inline Mask matches(const Board& b) {
    Mask m{};
    for(int y=0;y<N;++y) for(int x=0;x<N;++x) {
        int i=y*N+x, t=b[i]; if(!ordinary(t)) continue;
        if(x+2<N && b[i+1]==t && b[i+2]==t) m[i]=m[i+1]=m[i+2]=true;
        if(y+2<N && b[i+N]==t && b[i+2*N]==t) m[i]=m[i+N]=m[i+2*N]=true;
    }
    return m;
}
inline bool any(const Mask& m){return std::ranges::any_of(m,[](bool v){return v;});}
inline bool adjacent(int a,int b){return a>=0&&b>=0&&a<N*N&&b<N*N&&a!=b&&std::abs(a/N-b/N)<=1&&std::abs(a%N-b%N)<=1;}
inline bool valid(const Board& b,int a,int z){
    if(!adjacent(a,z)||b[a]<0||b[z]<0||b[a]==b[z])return false;
    if((b[a]==Rainbow && ordinary(b[z]))||(b[z]==Rainbow && ordinary(b[a])))return true;
    auto c=b;std::swap(c[a],c[z]);auto m=matches(c);return m[a]||m[z];
}
// One reward per simultaneous match wave, preferably at a swapped gem.
inline int rainbowReward(const Mask& m,bool enabled=true,int preferred=-1,int fallback=-1){
    if(!enabled || std::ranges::count(m,true)<=4)return -1;
    for(int i:{preferred,fallback})if(i>=0 && i<N*N && m[i])return i;
    return int(std::ranges::find(m,true)-m.begin());
}
inline int bombReward(const Mask& m,bool enabled=true,int preferred=-1,int fallback=-1){
    if(!enabled || std::ranges::count(m,true)!=4)return -1;
    for(int i:{preferred,fallback})if(i>=0 && i<N*N && m[i])return i;
    return int(std::ranges::find(m,true)-m.begin());
}
// The bomb consumes itself and only its immediate neighbors, clipped at edges.
inline Mask bombTargets(const Board& b,int origin){
    Mask m{};
    if(origin<0 || origin>=N*N || b[origin]!=Bomb)return m;
    for(int i=0;i<N*N;++i)
        m[i]=b[i]>=0 && (i==origin || adjacent(origin,i));
    return m;
}
// Called after the swap: the rainbow occupies the activation origin.
inline Mask rainbowTargets(const Board& b,int origin,int type){
    Mask m{};
    if(origin<0 || origin>=N*N || b[origin]!=Rainbow || !ordinary(type))return m;
    for(int i=0;i<N*N;++i)m[i]=(i==origin || b[i]==type);
    return m;
}
inline int addRandomSpecial(Board& b,std::mt19937& rng,int type){
    if(type!=Rainbow && type!=Bomb)return -1;
    std::vector<int> choices;
    for(int i=0;i<N*N;++i)if(ordinary(b[i]))choices.push_back(i);
    if(choices.empty())return -1;
    int i=choices[std::uniform_int_distribution<int>(0,int(choices.size())-1)(rng)];
    b[i]=type;
    return i;
}
inline int addRandomRainbow(Board& b,std::mt19937& rng){return addRandomSpecial(b,rng,Rainbow);}
inline int addRandomBomb(Board& b,std::mt19937& rng){return addRandomSpecial(b,rng,Bomb);}
inline bool has_move(const Board& b){if(std::ranges::find(b,Bomb)!=b.end())return true;for(int a=0;a<N*N;++a)for(int z=a+1;z<N*N;++z)if(valid(b,a,z))return true;return false;}
inline Board fresh(std::mt19937& rng){
    Board b{};
    do {for(int i=0;i<N*N;++i){
        do {b[i]=int(rng()%Types);}while((i%N>=2&&b[i]==b[i-1]&&b[i]==b[i-2])||(i/N>=2&&b[i]==b[i-N]&&b[i]==b[i-2*N]));
    }}while(!has_move(b));return b;
}
}
