#pragma once
#include "pilot.hpp"
#include <cstdio>

namespace heart {
// The player's entity has type 1. Isaac in the Cathedral is a separate NPC.
struct CathedralPilot : Pilot {
    int side=0;
    void sense(const View& v)override{
        Pilot::sense(v);
        if(!side || side*(v.player.pos.x-320)<-80)side=v.player.pos.x<320?-1:1;
        for(auto& a:dangers)if(a.radius<=22)a.radius+=2;
        for(auto& u:v.entities){
            if(u.type==102 && u.coll>=2 && u.hp>=970 && (target.type!=38 || (v.player.pos-target.pos).length()>132)){
                target=u;focus=u.type;
            }
            if(u.type==1000 && u.variant==19)
                dangers.push_back({u.pos,{}, {},45});
        }
    }
    float position(Body b,int t,int frame)const override{
        float cost=Pilot::position(b,t,frame);
        if(target.type==102){
            if(target.hp>970){
                // The fast spiral turns back towards the centre before it
                // reaches the two lateral walls. Leave room to sidestep tears.
                float y=b.pos.y-target.pos.y;
                return .18f*std::abs(b.pos.x-(320+side*250))+.091f*std::abs(y)
                     +.052f*b.vel.len2()+.18f*max(0.f,std::abs(y)-67);
            }
            float d=(b.pos-target.pos).length();
            cost+=.0035f*sq(max(0.f,203-d));
        }
        return cost;
    }
};
inline void cathedralTrace(const View& v,FILE* log,int life,int count){
    if(v.frame%4!=0 && life>0)return;
    fprintf(log,"T %d %d h%d %.0f %.0f",v.frame,count,life,v.player.pos.x,v.player.pos.y);
    for(auto& u:v.entities)if((u.type>=10 || u.type==7 || u.type==5 || u.type==4)
#if MEGA
             && (u.type!=1000 || (u.variant!=4 && u.variant!=11 && u.variant!=5 && u.variant!=63 && ((u.variant!=62 && u.variant!=23) || (u.pos-v.player.pos).length()<130)))
#endif
             && !(u.type==1000 && (u.variant==12||u.variant==13||u.variant==15||u.variant==21||u.variant==33||u.variant==68)))
        fprintf(log," |%d.%d %d:%d c%d %.0f,%.0f %.1f,%.1f r%.0f h%.1f a%.1f",u.type,u.variant,u.state,u.age,u.coll,u.pos.x,u.pos.y,u.vel.x,u.vel.y,u.radius,u.hp,u.angle);
    fprintf(log,"\n");
    if(v.frame%8==0 || life==0){
        fprintf(log,"B %d",v.frame);
        for(auto& u:v.entities)if(u.type==9)fprintf(log," |%d %.0f,%.0f %.2f,%.2f %.1f",u.variant,u.pos.x,u.pos.y,u.vel.x,u.vel.y,u.radius);
        fprintf(log,"\n");
    }
}
}
