#include "../src/isaac.hpp"
#include <cassert>
#include <cstdio>
using namespace heart;
int main(){
    CathedralPilot bot;
    View v;
    v.player={{560,280},{}};
    Unit boss{102,0,3,0,4,{320,280},{},25,2000,1,0};
    v.entities={boss};
    assert(bot.decide(v).fire==1 && bot.focus==102);
    assert(bot.position({{570,280},{}},10,0)<bot.position({{490,280},{}},10,0));
    v.player.pos={80,280};
    assert(bot.decide(v).fire==2);
    // Prefer the boss to a distant angelic baby, but defend against close ones.
    v.entities[0].hp=1400;
    v.entities.push_back({38,1,4,10,4,{260,280},{},13,25,1,0});
    bot.sense(v);
    assert(bot.focus==102);
    v.entities.back().pos={176,280};
    bot.sense(v);
    assert(bot.focus==38);
    // During the light sweep Isaac disappears. Avoid the column and do
    // not fire at the non-colliding boss or at visual particle effects.
    v.entities={{102,0,9,0,0,{60,140},{},25,988.5,1,0},
                {1000,19,0,0,0,{200,280},{},30,0,0,0},
                {1000,21,0,0,4,{100,300},{},0,0,0,0}};
    assert(bot.decide(v).fire==0 && !bot.focus);
    assert(bot.risk({200,280},2)>100 && bot.risk({100,300},2)==0);
    v.entities={boss};
    v.player={{570,280},{}};
    v.entities.push_back({9,4,0,0,4,{475,280},{8,0},8,0,1,0});
    for(int n=0;n<28;n++){
        v.frame=n;
        auto k=bot.decide(v);
        assert(k.move>=0 && k.move<9 && k.fire>=0 && k.fire<5);
        v.player=Pilot::advance(v.player,dirs[k.move]);
        v.entities.back().pos.x+=4;
        assert((v.player.pos-v.entities.back().pos).length()>19);
    }
    puts("Cathedral targeting, lights and dodging checks passed");
}
