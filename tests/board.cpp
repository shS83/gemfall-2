#include "board.hpp"
#include <iostream>
int main(){std::mt19937 rng(42);for(int i=0;i<1000;++i){auto b=gf::fresh(rng);if(gf::any(gf::matches(b))||!gf::has_move(b))return 1;}gf::Board b{};for(int i=0;i<64;++i)b[i]=(i/8+i%8)%8;b[0]=1;b[2]=1;b[9]=1;b[1]=2;if(!gf::valid(b,1,9)||gf::valid(b,0,63))return 2;std::cout<<"Board tests passed\n";}
