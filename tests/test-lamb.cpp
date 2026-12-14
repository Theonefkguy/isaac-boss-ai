#include "../src/lamb.hpp"
#include <cassert>
using namespace heart;
int main(){
    auto log=std::tmpfile();
    assert(log);
    LambPilot ai;
    LambFight monitor;
    Unit head{273,0,4,22,4,{320,280},{},13,2000,1,0};
    View v{{{530,280},{}},0,{head}};
    monitor.observe(v,log);
    assert(monitor.initial==2000 && !monitor.split && monitor.phase==0);
    assert(ai.decide(v).fire==1 && ai.focus==273);
    // Avoid a potentially explosive shot despite having room to miss its centre.
    v.entities[0].state=8;
    v.entities.push_back({9,0,0,0,4,{409,280},{7,0},5,0,1,0});
    ai.sense(v);
    assert(ai.risk({451,339},12)>200);
    v.frame=90;
    v.entities[0].state=4;
    ai.sense(v);
    assert(ai.risk({451,339},12)==0);
    v.entities[0].hp=999;
    v.entities[1]={273,10,4,0,4,{535,170},{},18,600,1,0};
    monitor.observe(v,log);
    ai.sense(v);
    assert(monitor.phase==1 && monitor.head==999 && monitor.body==600);
    assert(ai.target.variant==10);
    v.entities.erase(v.entities.begin()+1);
    monitor.observe(v,log);
    assert(monitor.phase==2 && monitor.body==0 && monitor.head>0);
    v.entities.clear();
    monitor.observe(v,log);
    assert(!monitor.head && !monitor.body && monitor.phase==2);
    assert(ai.decide(v).fire==0);
    // A static prefire cross and both rotation directions. Replaying an
    // identical initial position should steer us away from both axes.
    head.pos={295,340};head.hp=992;head.state=11;head.vel={};
    v.player={{505,323},{}};
    v.entities={head};
    for(int f=0;f<60;f++){
        v.frame=200+f;
        auto k=ai.decide(v);
        v.player=Pilot::advance(v.player,dirs[k.move]);
    }
    assert(std::abs(v.player.pos.y-310)>40 && std::abs(v.player.pos.x-295)>40);
    for(int sense:{-1,1}){
        LambPilot bot;
        View sweep;
        sweep.player={{395,215},{}};
        sweep.entities={head,{7,1,0,0,4,{295,310},{},16,0,1,-180}};
        for(int f=0;f<=110;f++){
            sweep.frame=f;
            float angle=sense*std::clamp(f-20,0,90);
            sweep.entities[1].angle=-180+angle;
            auto k=bot.decide(sweep);
            Vec off=sweep.player.pos-Vec{295,310};
            assert(std::abs(off.dot({std::cos(angle*rad),std::sin(angle*rad)}))>22);
            assert(std::abs(off.dot({-std::sin(angle*rad),std::cos(angle*rad)}))>22);
            sweep.player=Pilot::advance(sweep.player,dirs[k.move]);
        }
    }
    std::fclose(log);
    puts("Lamb targeting, damage zones and phase tracking passed");
}
