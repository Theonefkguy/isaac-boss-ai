#include "../src/satan.hpp"
#include <cassert>
using namespace heart;

int main(){
    SatanPilot ai;
    View v;
    v.player={{395,266},{}};
    Unit fallen{81,0,10,12,4,{300,285},{},20,384,1,0};
    v.entities={fallen};
    ai.sense(v);
    // Anticipate both axes of the cross, before there is a laser entity.
    assert(ai.risk({400,265},18)>500);
    assert(ai.risk({300,350},18)>500);
    assert(ai.risk({390,350},18)==0);
    // When chased down the top lane, move away and round the corner.
    v.player={{365,180},{}};
    fallen.state=9;fallen.pos={220,180};
    v.entities={fallen};
    for(int i=0;i<85;i++){
        v.frame=i;
        Keys k=ai.decide(v);
        auto& chaser=v.entities.front();
        Vec d=v.player.pos-chaser.pos;
        chaser.vel=chaser.vel*.8f+d*(1.4f/d.length());
        chaser.pos=chaser.pos+chaser.vel*.5f;
        v.player=Pilot::advance(v.player,dirs[k.move]);
        assert((v.player.pos-chaser.pos).length()>44);
    }
    assert(v.player.pos.y>300);
    v.player={{360,310},{}};
    v.entities={{55,1,8,0,4,{430,310},{},13,3.5,1,0}};
    assert(ai.decide(v).fire==0);
    v.entities[0].pos.x=538;
    assert(ai.decide(v).fire==2);

    // The lateral firing lane must fit inside the sweeping hand laser,
    // without running into Satan. Test mirrored approaches from both sides.
    for(int side:{1,-1}){
        SatanPilot test;
        v.player={{320.f+side*201.f,245},{}};
        for(int tick=0;tick<100;tick++){
            v.frame=6000+tick;
            v.entities={{84,0,10,tick/2,4,{320,245},{},30,600,1,0}};
            if(tick>=36 && tick<88){
                float a=60.75f+1.5f*(tick/2-18);
                v.entities.push_back({7,1,0,0,4,{320.f+100.f*side,185},{},16,0,0,side==1?a:180-a});
            }
            auto k=test.decide(v);
            v.player=Pilot::advance(v.player,dirs[k.move]);
            float x=side*(v.player.pos.x-320);
            if(tick>=36 && tick<88){
                float a=(60.75f+1.5f*(tick/2-18))*rad;
                assert((100-x)*std::sin(a)+(v.player.pos.y-185)*std::cos(a)>28);
            }
            assert((v.player.pos-Vec{320,245}).length()>43);
        }
    }

    // An uncollidable shadow still requires an early exit. Leave room
    // for the death explosion of a leech caught by the foot.
    for(float x:{128.f,320.f,512.f}){
        SatanPilot test;
        v.player={{x,280},{}};
        v.entities={{84,10,7,0,0,{x,280},{},55,600,1,0}};
        for(int n=0;n<52;n++){
            v.frame=12000+n;
            v.entities.front().age=n/2;
            auto k=test.decide(v);
            v.player=Pilot::advance(v.player,dirs[k.move]);
        }
        assert((v.player.pos-v.entities.front().pos).length()>150);
    }

    // Empty intervals and the inert zero-hp statue are not a victory.
    Encounter e;
    FILE* log=tmpfile();
    assert(log);
    v.frame=0;
    Unit statue{84,0,3,0,0,{320,240},{},30,0,0,0};
    v.entities={statue};
    e.update(v,log,1,6);
    assert(e.started && !e.cleared && e.phase==0);
    v.frame=300;
    v.entities.push_back(fallen);
    e.update(v,log,2,6);
    assert(e.phase==1 && e.hp==384);
    v.entities[1].hp=192;
    v.entities.push_back(v.entities[1]);
    e.update(v,log,3,6);
    assert(e.phase==2 && e.hp==384);
    v.entities.clear();
    e.update(v,log,0,6);
    assert(!e.cleared);
    statue.coll=4;statue.hp=600;
    v.entities={statue};
    e.update(v,log,1,6);
    assert(e.phase==3 && !e.cleared);
    v.entities.clear();
    e.update(v,log,0,6);
    assert(!e.cleared);
    statue.variant=10;
    v.entities={statue};
    e.update(v,log,1,6);
    assert(e.phase==4 && !e.cleared);
    v.entities.clear();
    e.update(v,log,0,6);
    assert(e.cleared);
    fclose(log);
    puts("Satan controller and encounter checks passed");
}
