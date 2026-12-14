#pragma once
#include "pilot.hpp"

namespace heart {
// Chest boss 102.1. Separate the orbiting shield (96) from chasing flies (18).
struct BlueBabyPilot : Pilot {
    Unit baby{};
    int side=0;
    bool fixed=false, chased=false;
    int escape=0;
    void sense(const View& v)override{
        Pilot::sense(v);
        baby={};chased=false;fixed=false;
        for(const auto& u:v.entities)if(u.type==102 && u.variant==1)baby=u;
        if(!side || side*(v.player.pos.x-320)<-75)side=v.player.pos.x<320?-1:1;
        for(auto& a:dangers)if(a.radius<=23)a.radius+=3;
        if(!baby.type)return;
        fixed=baby.hp>1000 && (baby.pos-Vec{320,280}).len2()<25;
        target=baby.coll>=2 && baby.hp>0?baby:Unit{};
        float nearest=132;
        for(const auto& u:v.entities){
            if(u.type!=18 || u.hp<=0 || u.coll<2 || (u.pos-baby.pos).length()<79)continue;
            float d=(u.pos-v.player.pos).length();
            if(d<190)chased=true;
            if(d<nearest){nearest=d;target=u;}
        }
        focus=target.type;
        // When trapped between a moving boss and the short wall, pick the
        // longer way round its orbit. Keep that choice until we get past it.
        Vec p=v.player.pos;
        Vec d=p-baby.pos;
        if(fixed || d.length()>222 || d.x*(baby.pos.x-320)<-2800)escape=0;
        if(!fixed && !escape && d.length()<183 && (p.x-320)*d.x>0 &&
                std::abs(p.x-320)>134 && std::abs(d.x)>std::abs(d.y)*.75f)
            escape=baby.pos.y<280?1:-1;
    }
    float position(Body b,int t,int frame)const override{
        Vec p=b.pos;
        Vec d=p-(baby.pos+baby.vel*(t*.4f));
        float wallX=min(p.x-70,570-p.x),wallY=min(p.y-150,410-p.y);
        float edge=min(wallX,wallY);
        if(!baby.type)return Pilot::position(b,t,frame);
        if(fixed && !chased && target.type==102){
            float y=std::abs(d.y);
            return .14f*std::abs(p.x-(320+side*235))+.09f*y+.022f*b.vel.len2()
                   +.003f*sq(max(0.f,y-76));
        }
        float cost=Pilot::position(b,t,frame);
        // Keep room to dodge a second attacker even when the nearest one is
        // a fly. Distance to the boss matters regardless of the current aim.
        cost+=.007f*sq(max(0.f,48-edge))+.005f*sq(max(0.f,118-wallX-wallY));
        if(chased){
            cost+=.007f*sq(max(0.f,97-wallX));
            for(auto& a:dangers)if(a.margin && a.radius<45){
                float gap=(p-(a.pos+a.vel*t)).length();
                cost+=.005f*sq(max(0.f,116-gap));
            }
        }
        if(fixed)return cost+.012f*sq(max(0.f,169-d.length()))+.040f*std::abs(p.x-(320+side*205));
        // Break alignment early enough to get out of a closing corner.
        if(escape){
            float across=baby.pos.x<320?1:-1;
            float turn=max(0.f,137-escape*d.y);
            return .42f*cost+.23f*turn+.37f*max(0.f,158-across*d.x)
                   +.013f*sq(max(0.f,148-d.length()));
        }
        return cost+.009f*sq(max(0.f,213-d.length()));
    }
    // Fit from projectile tracks sampled in the Chest. The small bullets
    // fired by a Pooter keep speed 7, unlike the accelerating boss tears.
    struct Seekers {
        std::array<Body,16> balls;
        int count=0;
        void take(const View& v, std::vector<Threat>& linear){
            for(auto& u:v.entities){
                if(u.type!=9 || u.variant!=0 || std::abs(u.vel.length()-7)<.02f ||
                   (u.pos-v.player.pos).length()>225 || count==int(balls.size()))continue;
                auto it=std::find_if(linear.begin(),linear.end(),[&](const Threat& a){
                    return (a.pos-u.pos).len2()<.001f && (a.vel-u.vel*.5f).len2()<.001f;
                });
                if(it==linear.end())continue;
                balls[count++]={u.pos,u.vel};
                linear.erase(it);
            }
        }
        float step(Vec player,int t){
            float total=0;
            for(int i=0;i<count;i++){
                auto& a=balls[i];
                a.pos=a.pos+a.vel;
                Vec delta=player-a.pos;
                float d=delta.length();
                if(d<100)a.vel=a.vel*.92f+delta*(1.30f/max(.01f,d));
                if(d<37){
                    total+=.046f*sq(37-d)+2.6f*sq(max(0.f,25-d));
                    if(d<20)total+=1200+75*(20-d);
                }
            }
            return total*max(.35f,1.f-.022f*t);
        }
    };
    // A straight extrapolation leaves the same safe gaps in every branch.
    // Each candidate here carries its own copy of the homing trajectories.
    void seekSearch(Body b,const Seekers& live,int frame,int depth,int first,float cost){
        static constexpr int split[]={0,6,14,24};
        for(int m=0;m<9;m++){
            int initial=depth?first:m;
            float c=cost+(!depth && m!=lastMove?.12f:0);
            Body future=b;
            Seekers predicted=live;
            for(int t=split[depth]+2;t<=split[depth+1];t+=2){
                future=advance(advance(future,dirs[m]),dirs[m]);
                c+=risk(future.pos,t)+predicted.step(future.pos,t);
                if(c>=best)break;
                c+=position(future,t,frame)*.25f;
            }
            if(c>=best)continue;
            if(depth<2)seekSearch(future,predicted,frame,depth+1,initial,c);
            else{best=c;chosen=initial;}
        }
    }
    Keys decide(const View& v){
        sense(v);
        Seekers live{};
        live.take(v,dangers);
        best=1e20f;chosen=0;
        if(live.count)seekSearch(v.player,live,v.frame,0,0,0);
        else search(v.player,v.frame,0,0,0);
        lastMove=chosen;
        return {chosen,aim(v)};
    }
    int aim(const View& v)const override{
        float least=1e9;
        int fire=0;
        for(auto& u:v.entities){
            if(u.type<10 || u.type>=1000 || u.type==96 || u.hp<=0 || u.coll<2)continue;
            Vec d=u.pos-v.player.pos;
            for(int i=1;i<=4;i++){
                float err=miss(v.player,d,i,u.vel*(fixed && u.type==102?0.f:.65f));
                float cost=.18f*err+max(0.f,err-u.radius-3)*3+.012f*d.length();
                if(u.type==focus)cost-=9;
                if(u.type==102)cost-=8;
                if(cost<least){least=cost;fire=i;}
            }
        }
        return fire;
    }
};
}
