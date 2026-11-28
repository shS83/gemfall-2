#pragma once
#include <array>
#include <vector>
#include <random>
#include <algorithm>
#include <utility>
namespace gf {
constexpr int N=8, Types=8;
using Board=std::array<int,N*N>;
using Mask=std::array<bool,N*N>;
inline Mask matches(const Board& b) {
    Mask m{};
    for(int y=0;y<N;++y) for(int x=0;x<N;++x) {
        int i=y*N+x, t=b[i]; if(t<0) continue;
        if(x+2<N && b[i+1]==t && b[i+2]==t) m[i]=m[i+1]=m[i+2]=true;
        if(y+2<N && b[i+N]==t && b[i+2*N]==t) m[i]=m[i+N]=m[i+2*N]=true;
    }
    return m;
}
inline bool any(const Mask& m){return std::ranges::any_of(m,[](bool v){return v;});}
inline bool adjacent(int a,int b){return a>=0&&b>=0&&a<N*N&&b<N*N&&a!=b&&std::abs(a/N-b/N)<=1&&std::abs(a%N-b%N)<=1;}
inline bool valid(const Board& b,int a,int z){
    if(!adjacent(a,z)||b[a]<0||b[z]<0||b[a]==b[z])return false;
    auto c=b;std::swap(c[a],c[z]);auto m=matches(c);return m[a]||m[z];
}
inline bool has_move(const Board& b){for(int a=0;a<N*N;++a)for(int z=a+1;z<N*N;++z)if(valid(b,a,z))return true;return false;}
inline Board fresh(std::mt19937& rng){
    Board b{};
    do {for(int i=0;i<N*N;++i){
        do {b[i]=int(rng()%Types);}while((i%N>=2&&b[i]==b[i-1]&&b[i]==b[i-2])||(i/N>=2&&b[i]==b[i-N]&&b[i]==b[i-2*N]));
    }}while(!has_move(b));return b;
}
}
