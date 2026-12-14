#define MEGA 1
#include "../src/mega-satan.hpp"
#include <cassert>
using namespace heart;
int main(){
    FILE* log=std::tmpfile();
    assert(log);
    Unit h{274,0,3,0,4,{320,260},{},50,3000,0,0};
    Unit l{274,1,3,0,4,{200,360},{},45,600,0,0};
    Unit r=l;r.pos.x=440;r.variant=2;
    View v{{{320,368},{}},0,{h,l,r}};
    MegaFight fight;
    fight.update(v,log,3);
    assert(fight.started && fight.phase==1 && fight.hp==3000 && fight.handHP==1200);
    MegaPilot ai;
    assert(ai.decide(v).fire==3);
    // Steering has to start before the beam is spawned, even at rest.
    v.entities[0].state=8;
    for(int t=0;t<155;t++){
        v.frame=t;
        if(t==72)v.entities.push_back({7,6,0,0,4,{320,260},{},80,0,1,90});
        auto k=ai.decide(v);
        if(t>=70)assert(std::abs(v.player.pos.x-320)>95);
        for(auto hand:{l,r})assert((v.player.pos-hand.pos).length()>56);
        v.player=Pilot::advance(v.player,dirs[k.move]);
        assert(v.player.pos.y>=350 && v.player.pos.y<=690);
    }
    // Hold outside the delayed shock wave even after the hand is solid.
    v={{{320,368},{}},200,{h,l,r}};
    v.entities[2].state=8;v.entities[2].coll=0;
    for(int t=0;t<120;t++){
        v.frame=200+t;
        auto& hand=v.entities[2];
        hand.age=t/2;hand.pos.x=max(320.f,440-t*2.5f);
        if(t>=64)hand.coll=4;
        v.player=Pilot::advance(v.player,dirs[ai.decide(v).move]);
        if(t>=64)assert(v.player.pos.y>550);
    }
    // A wave break or loss of both hands is never a victory.
    h.coll=0;
    v.entities={h,{63,0,3,0,4,{140,600},{},20,160,1,0}};
    fight.update(v,log,1);
    assert(fight.phase==2 && fight.waveHP==160 && !fight.defeated);
    // Reproduce the no-fire stall: Pestilence is still solid and
    // attacking after exactly 80 basic tears took it down to 0.0 HP.
    v.entities[1]={64,0,8,9,4,{280,580},{},25,0,1,0};
    v.player={{280,405},{}};
    v.frame=4768;
    fight.update(v,log,4);
    assert(fight.phase==2 && fight.adds==1 && fight.waveHP==0 && !fight.defeated);
    assert(ai.decide(v).fire==4 && ai.focus==64);
    // The mount also remains in the boss count with a negative reading.
    v.entities[1]={66,20,4,0,4,{362,523},{-14.4,0},25,-42.5,0,0};
    fight.update(v,log,4);
    assert(fight.adds==1 && fight.waveHP==0 && !fight.defeated);
    assert(ai.decide(v).fire!=0 && ai.focus==66);
    v.entities[1].coll=0;
    assert(ai.decide(v).fire==0);
    v.entities.clear();
    fight.update(v,log,0);
    assert(!fight.defeated);
    h.type=275;h.hp=2000;h.coll=4;
    v.entities={h};
    fight.update(v,log,1);
    assert(fight.skull && fight.phase==3 && fight.hp==2000 && !fight.defeated);
    v.entities[0].hp=0;
    fight.update(v,log,1);
    assert(!fight.defeated);
    v.entities.clear();
    fight.update(v,log,0);
    assert(fight.defeated && fight.hp==0);
    for(int side:{1,-1}){
        MegaPilot ai;
        Unit k{41,0,8,0,4,{320.f-side*184,520},{side*5.f,0},13,20,0,0};
        View v{{{320,520},{}},0,{k}};
        int behind=0;
        float closest=1000;
        for(int f=0;f<150;f++){
            v.frame=f;
            auto& m=v.entities[0];
            auto keys=ai.decide(v);
            Vec d=v.player.pos-m.pos;
            closest=min(closest,d.length());
            if(side*d.x<-60 && std::abs(d.y)<17 && keys.fire==(side<0?1:2))behind++;
            v.player=Pilot::advance(v.player,dirs[keys.move]);
            m.pos=m.pos+m.vel*.5f;
        }
        printf("closest=%.1f, trailing fire frames=%d\n",closest,behind);
        assert(closest>30 && behind>16);
    }
    // Famine must still be given space while Isaac aims at Pestilence.
    v={{{184,605},{}},14812,{{63,0,9,1,4,{144,663},{},25,70,0,0},
                             {64,0,8,21,4,{222,437},{},25,101.5,0,0}}};
    ai.sense(v);
    assert(ai.risk({178,611},2)>500 && ai.risk({370,561},2)<1);
    assert(ai.risk(v.player.pos,2)>2);
    for(int i=0;i<18;i++){
        v.player=Pilot::advance(v.player,dirs[ai.decide(v).move]);v.frame++;
    }
    assert((v.player.pos-v.entities[0].pos).length()>95);
    // An ordinary bomb must be identified as Wrath's at its birth.
    // If the same slot is reused it needs a fresh attribution.
    WrathBombs bombs;
    Unit bomb{4,0,0,0,4,{181,400},{},12,0,0,0,123};
    v={{{320,520},{}},0,{bomb}};
    assert(!bombs.check(v,log));
    v.entities.push_back({48,0,8,3,4,{180,400},{},14,55,1,0});
    assert(bombs.check(v,log));
    v.entities.resize(1);
    v.entities[0].pos={295,514};
    assert(bombs.check(v,log));
    v.entities.clear();assert(bombs.check(v,log));
    v.entities={bomb};assert(!bombs.check(v,log));
    v.entities[0].variant=4;assert(bombs.check(v,log));
    v.entities[0].variant=2;assert(!bombs.check(v,log));
    // Gabriel fired a horizontal beam at y=662, with Isaac just 12
    // units off its axis. React to the windup at the bottom wall.
    MegaPilot angel;
    v={{{408,647},{3.5f,0}},44376,{{272,1,9,0,4,{277,657},{6.1f,.6f},22,732.5f,1,0}}};
    for(int n=0;n<64;n++){
        auto& u=v.entities[0];
        u.age=(n/2)%26;
        auto k=angel.decide(v);
        v.player=Pilot::advance(v.player,dirs[k.move]);
        u.pos=u.pos+u.vel*.5f;u.vel=u.vel*.845f;
        v.frame++;
    }
    assert(v.player.pos.y<625 && std::abs(v.player.pos.x-296)>35);
    // An aimed spread leaves little room to turn after the shot.
    v={{{473,635},{0,2}},41356,{{271,1,8,0,4,{473,555},{0,5},22,376.5f,1,0}}};
    for(int n=0;n<90;n++){
        auto& u=v.entities[0];u.age=n/2;
        if(n==54){
            Vec d=v.player.pos-u.pos;
            assert(std::abs(d.x*v.player.vel.y-d.y*v.player.vel.x)>3*d.length());
            float center=std::atan2(d.y,d.x);
            for(int i=-2;i<=2;i++){
                float a=center+i*12*rad;
                v.entities.push_back({9,0,0,0,4,v.entities[0].pos,{9.61f*std::cos(a),9.61f*std::sin(a)},5,0,1,0});
            }
        }
        auto k=angel.decide(v);
        v.player=Pilot::advance(v.player,dirs[k.move]);
        for(auto& a:v.entities){
            a.pos=a.pos+a.vel*.5f;
            if(a.type==271)a.vel=a.vel*.845f;
            if(a.type==9)assert((a.pos-v.player.pos).length()>16);
        }
        v.frame++;
    }
    // A projectile from the skull has constant reported velocity and
    // oscillates across it. Compare its predicted location with an
    // independent later sample from the same track.
    MegaPilot skull;
    auto wiggle=[](int f){
        return Vec{305+.02f*f+(15.25f+.089f*f)*std::sin(f*.1044f+3.5344f),281+1.5f*f};
    };
    v={{{288,471},{}},0,{{9,0,0,0,4,{},{.04f,3.f},5,0,1,0,501}}};
    for(int f=0;f<=112;f++){
        v.frame=f;v.entities[0].pos=wiggle(f-f%2);
        skull.forecast(v);
    }
    for(int t=8;t<=36;t+=2){
        const auto& list=skull.skullPositions[t/2];
        assert(list.size()==1 && (list[0].pos-wiggle(112+t)).length()<6);
    }
    // With no wiggle the same predictor follows a straight shot.
    v.entities[0].token=502;
    for(int f=0;f<=32;f++){
        v.frame=200+f;v.entities[0].pos={290,389.f+3*(f/2)};
        v.entities[0].vel={0,3};
        skull.forecast(v);
    }
    assert((skull.skullPositions[10].at(0).pos-Vec{290,467}).length()<.1f);
    std::fclose(log);
    puts("Mega Satan beam, slam, wave and skull checks passed");
}
