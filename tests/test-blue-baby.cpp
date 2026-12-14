#include "../src/blue-baby.hpp"
#include <cassert>
#include <cstdio>
using namespace heart;
int main(){
    BlueBabyPilot pilot;
    View v;
    v.player={{550,280},{}};
    Unit boss{102,1,3,0,4,{320,280},{},25,2000,1,0};
    v.entities={boss};
    auto keys=pilot.decide(v);
    assert(keys.fire==1 && pilot.focus==102);
    assert(pilot.position({{555,280},{}},12,0)<pilot.position({{400,280},{}},12,0));
    v.player.pos={89,280};
    assert(pilot.decide(v).fire==2);
    v.entities.front().coll=0;
    assert(!pilot.decide(v).fire && !pilot.focus);
    // The blue shield flies have a health field but should never be chased.
    Unit shield{96,0,4,9,2,{341,280},{},13,300,1,0};
    v.entities.push_back(shield);
    assert(!pilot.decide(v).fire && !pilot.focus);
    v.entities={boss,shield,{18,0,3,0,4,{173,280},{-3,0},17,5,1,0}};
    pilot.sense(v);
    assert(pilot.focus==18 && pilot.chased);
    // The 96.0 in this recorded corner situation used to override the boss.
    v.player={{490,400},{}};
    boss.hp=526.5f;boss.pos={484,314};shield.pos={487,334};
    v.entities={boss,shield};
    pilot.sense(v);
    assert(pilot.focus==102 && !pilot.chased && !pilot.fixed);
    v.player={{98,213},{}};
    v.entities.front().pos={168,278};
    pilot.sense(v);
    assert(pilot.escape==1);
    assert(pilot.position({{137,384},{}},10,0)<pilot.position({{74,164},{}},10,0));
    boss.hp=2000;boss.pos={320,280};
    v.entities={boss};
    v.player.pos={550,280};
    v.entities.push_back({9,0,0,0,4,{436,280},{9,0},8,0,1,0});
    for(int n=0;n<30;n++){
        v.frame=n;
        auto k=pilot.decide(v);
        assert(k.move>=0 && k.move<=8 && k.fire>=0 && k.fire<=4);
        v.player=Pilot::advance(v.player,dirs[k.move]);
        v.entities.back().pos.x+=4.5;
        assert((v.player.pos-v.entities.back().pos).length()>19);
    }
    // At 19496 in the second attempt a homing projectile approached from
    // below. A four-tick prediction should agree with the recorded turn.
    BlueBabyPilot::Seekers seeker{};
    v.player={{369,182},{}};
    v.entities={{9,0,0,0,4,{309,250},{-1.01f,-8.13f},5,0,1,0},
                {9,0,0,0,4,{287,183},{-3.47f,-6.08f},5,0,1,0}};
    pilot.sense(v);
    seeker.take(v,pilot.dangers);
    assert(seeker.count==1 && pilot.dangers.size()==1);
    for(Vec p:std::array<Vec,4>{{{367.5f,181.6f},{368.1f,180.7f},{370.5f,180.1f},{374.4f,179.7f}}})
        seeker.step(p,2);
    assert((seeker.balls[0].pos-Vec{311,216}).length()<1.6f);
    assert((seeker.balls[0].vel-Vec{2.88f,-8.59f}).length()<.25f);
    auto other=seeker;
    other.step({270,290},10);
    seeker.step({378,180},10);
    assert((other.balls[0].vel-seeker.balls[0].vel).length()>1.f);
    puts("Chest targeting, shield flies, corner escape and incoming bullet tests passed");
}
