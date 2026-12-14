#include "../src/pilot.hpp"
#include <cassert>
#include <cstdio>
using namespace heart;
int main(){
    Pilot pilot;
    View v;
    v.player={{320,380},{}};
    Unit boss{78,0,8,1,4,{320,280},{},35,950,0,0};
    v.entities={boss};
    assert(pilot.decide(v).fire==3);
    assert(pilot.focus==78);
    // Retracted bosses do not become targets, nor does the guts decoration.
    v.entities[0].coll=0;
    v.entities.push_back({78,10,0,0,0,{320,255},{},0,0,0,0});
    assert(pilot.decide(v).fire==0);
    assert(pilot.focus==0);
    // The eye has locked on horizontally. Leave the ray before it fires.
    v.player={{320,280},{}};
    v.entities={{60,0,8,0,4,{140,280},{},13,20,1,0}};
    for(int i=0;i<20;++i){
        v.entities[0].age=i/2;
        v.frame=i;
        Keys k=pilot.decide(v);
        assert(k.move>=0&&k.move<=8&&k.fire>=0&&k.fire<=4);
        v.player=Pilot::advance(v.player,dirs[k.move]);
    }
    assert(std::abs(v.player.pos.y-280)>22);
    // A projectile crossing the firing lane must cause a dodge and no collision.
    v.player={{320,380},{}};
    v.entities={boss,{9,0,0,0,4,{320,319},{0,6},5,10,0,0}};
    for(int i=0;i<30;++i){
        v.frame=i;
        Keys k=pilot.decide(v);
        v.player=Pilot::advance(v.player,dirs[k.move]);
        v.entities[1].pos.y+=3;
        assert((v.player.pos-v.entities[1].pos).length()>15);
    }
    // A collapsing Globin is a collision hazard until the game removes it.
    v.entities={{24,0,4,3,4,{120,296},{},13,0,1,0}};
    pilot.sense(v);
    assert(!pilot.focus && pilot.risk({122,300},2)>100);
    // A hazard behind an eye's ray poses no beam risk.
    v.entities={{60,0,8,10,4,{250,250},{},13,20,1,0}};
    pilot.sense(v);
    assert(pilot.risk({150,250},2)==0 && pilot.risk({350,250},2)>100);
    puts("6 pilot checks passed");
}
