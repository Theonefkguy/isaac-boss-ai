#pragma once
#include "pilot.hpp"
#include <cstdio>

namespace heart {
struct Encounter {
    int state=-1,adds=0,phase=0;
    float initial=0,hp=0;
    bool started=false,active=false,cleared=false;
    void update(const View& v,FILE* log,int count,int life){
        active=false; adds=0; hp=0;
        bool feet=false,body=false;
        int fallen=0;
        float minionHP=0,bodyHP=0,footHP=0;
        for(const auto& u:v.entities){
            if(u.type==84){
                active=true;
                if(!u.variant){
                    if(!v.frame){initial=u.hp;started=true;}
                    state=u.state*10+u.coll;
                    body=u.coll>=2;
                    bodyHP=u.hp;
                }else if(u.variant==10){feet=true;footHP=max(footHP,u.hp);}
            }else if(u.type==81){
                if(u.coll>=2){fallen++;minionHP+=max(0.f,u.hp);}
            }else if(u.type>=10 && u.coll>=2)adds++;
        }
        int old=phase;
        if(fallen && !phase)phase=1;
        if(phase==1 && fallen>=2)phase=2;
        if(phase==2 && !fallen && body)phase=3;
        if(phase==3 && feet)phase=4;
        hp=phase<=2?minionHP:phase==3?bodyHP:max(bodyHP,footHP);
        if(phase==4 && !active && !count){cleared=true;hp=0;}
        if(old!=phase)fprintf(log,"PHASE %d frame=%d hp=%.1f\n",phase,v.frame,hp);
        if(phase==3 && v.frame%4==0)for(const auto& u:v.entities)
            if(u.type==9 && u.vel.len2()>0)
                fprintf(log,"B %d %.1f,%.1f %.2f,%.2f r%.1f\n",v.frame,u.pos.x,u.pos.y,u.vel.x,u.vel.y,u.radius);
        if(v.frame%4==0||life==0){
            fprintf(log,"T %d %d p%d h%d %.0f %.0f",v.frame,count,phase,life,v.player.pos.x,v.player.pos.y);
            for(const auto& u:v.entities)if(u.type>=10 || u.type==7 || u.type==5)
                fprintf(log," |%d.%d %d:%d c%d %.0f,%.0f %.1f,%.1f r%.0f h%.1f a%.1f",u.type,u.variant,u.state,u.age,u.coll,u.pos.x,u.pos.y,u.vel.x,u.vel.y,u.radius,u.hp,u.angle);
            fprintf(log,"\n");
        }
    }
};
struct SatanPilot : Pilot {
    // The Fallen telegraphs an axial cross. Its lasers can move with the
    // source for a few frames after the charge ends, even while fading.
    void addCross(const Unit& enemy){
        int start=std::max(0,2*(19-enemy.age));
        Vec origin=enemy.pos+Vec{0,-20};
        for(int i=1;i<=4;i++)
            dangers.push_back({origin,{},dirs[i],33,start,max(0,2*(57-enemy.age)),true});
    }
    bool chase=false,body=false;
    int orbit=1;
    int side=1;
    bool sweeping=false,stomping=false;
    Vec devil{};
    Unit feet[2]{};
    int footCount=0;
    float footPlan(Body p,int t)const{
        float penalty=0,attack=13;
        for(int i=0;i<footCount;i++){
            const auto& foot=feet[i];
            float age=foot.age+t*.5f;
            if(age>76)continue;
            Vec d=foot.pos-p.pos;
            float r=d.length();
            // Leave the shadow at once. Keep an axial firing line within
            // tear range while the foot is down, then follow the next shadow.
            if(age<31)
                penalty+=.0024f*sq(max(0.f,min(177.f,age*7.f)-r));
            if(age<8)continue;
            int dir=std::abs(d.x)>std::abs(d.y)?(d.x<0?1:2):(d.y<0?3:4);
            float loss=.023f*std::abs(r-173)+.052f*max(0.f,miss(p,d,dir)-36);
            attack=min(attack,loss);
        }
        float edge=min(min(p.pos.x-70,570-p.pos.x),min(p.pos.y-150,410-p.pos.y));
        return penalty+attack+.002f*sq(max(0.f,52-edge))+.035f*p.vel.len2();
    }
    struct Pursuit{
        Body pursuers[2];
        int n=0;
        float step(Body p){
            float cost=0;
            for(int i=0;i<n;i++){
                auto& u=pursuers[i];
                u.pos=u.pos+u.vel;
                Vec delta=p.pos-u.pos;
                Vec lead=delta+p.vel*9.f;
                u.vel=u.vel*.8f+lead*(1.4f/max(1.f,lead.length()));
                float gap=delta.length();
                cost+=.002f*sq(max(0.f,85-gap))+.33f*sq(max(0.f,44-gap));
                if(gap<32)cost+=450;
            }
            return cost;
        }
    } pursuit;
    // A chaser can cut across the inside of a turn. Use the whole candidate
    // path to predict the chase, including the change of direction.
    void flee(Body b,Pursuit chaseState,int depth,int first,float cost){
        static constexpr int times[]={0,8,20,36,54};
        for(int m=stomping?0:1;m<=8;m++){
            int initial=depth?first:m;
            float c=cost+(!depth && m!=lastMove?.2f:0);
            Body p=b;
            Pursuit next=chaseState;
            for(int t=times[depth]+2;t<=times[depth+1];t+=2){
                p=advance(advance(p,dirs[m]),dirs[m]);
                float weight=1.f-.010f*t;
                c+=weight*next.step(p);
                c+=risk(p.pos,t);
                if(c>=best)break;
                if(stomping){
                    c+=weight*footPlan(p,t);
                    continue;
                }
                Vec guide=runDirection(p.pos+p.vel*4);
                c+=weight*(.40f*(p.vel-guide).len2()+1.26f*sq(4.4f-p.vel.length()));
                if(t%4==0) c+=.006f*sq(max(0.f,116-std::min(570-p.pos.x,p.pos.x-70)-std::min(p.pos.y-150,410-p.pos.y)));
            }
            if(c>=best)continue;
            if(depth<3)flee(p,next,depth+1,initial,c);
            else{best=c;chosen=initial;}
        }
    }
    Keys decide(const View& v){
        sense(v);
        best=1e20f;chosen=0;
        if(chase || stomping)flee(v.player,pursuit,0,0,0);
        else search(v.player,v.frame,0,0,0);
        lastMove=chosen;
        return {chosen,aim(v)};
    }

    // On a charge, run around the perimeter. Round the ends of the
    // straightaways before momentum can pin Isaac against a wall.
    Vec runDirection(Vec p)const{
        Vec offset=p-Vec{std::clamp(p.x,193.f,447.f),280.f};
        float d=offset.length();
        Vec normal=d<1.f?Vec{0,-1}:offset*(1.f/d);
        Vec guide=Vec{-normal.y,normal.x}*float(orbit)+normal*std::clamp((106.f-d)*.017f,-1.f,1.f);
        return guide*(4.4f/guide.length());
    }
    float position(Body b,int t,int frame)const override{
        if(frame<298 && !target.type)return .08f*(b.pos-Vec{482,270}).length()+.06f*b.vel.len2();
        float cost=Pilot::position(b,t,frame);
        if(target.type==81){
            cost+=.0032f*sq(max(0.f,207-(target.pos-b.pos).length()));
        }
        if(body){
            if(sweeping){
                // Each hand starts a ray 100 units from the centre. The gap
                // between the body and a hand is safe throughout its sweep.
                Vec lane=devil+Vec{float(side)*59,-15};
                return .18f*(b.pos-lane).length()+.12f*b.vel.len2();
            }
            if(target.state==8){
                // Travel across the fan as it is fired, then turn back for
                // the second volley. The individual bullets still take priority.
                float dt=target.age*2+t;
                float y=dt<=24?216:dt<=57?216+4.2f*(dt-24):
                        dt<=62?354:max(214.f,354.f-4.32f*(dt-62));
                Vec lane=devil+Vec{float(side)*131,y-245.f};
                float vy=dt<25?0.f:dt<56?4.25f:dt<61?0.f:dt<93?-4.25f:0.f;
                return .16f*(b.pos-lane).length()+.23f*sq(b.vel.y-vy);
            }
            float dx=std::abs(b.pos.x-target.pos.x);
            cost+=.0018f*sq(max(0.f,157-dx));
        }
        return cost;
    }
    void sense(const View& v)override{
        Vec evade=v.player.vel*.09f;
        pursuit.n=footCount=0;
        chase=body=sweeping=stomping=false;
        Pilot::sense(v);
        for(auto& a:dangers)
            if(a.beam)a.radius=31;
            else if(a.radius<25)a.radius+=4;
            else if(a.radius==43)a.radius=37;
        for(const auto& u:v.entities){
            // The inactive statue still blocks the middle grid tile.
            if(u.type==84 && !u.variant && u.state<=3 && !u.coll)
                dangers.push_back({{320,240},{},{},39});
            if(u.type==81 && u.state==10){
                addCross(u);
                // Prefer the wide side while a second Fallen gives chase.
                Vec p=u.pos+Vec{0,-20};
                for(int j=1;j<=4;j++){
                    auto d=dirs[j];
                    auto toWall=d.dot(Vec{320,280}-p)+(d.x?250:130);
                    if(toWall>=100 || u.age>13)continue;
                    Vec q=p+d*(toWall*.5f);
                    dangers.push_back({q,{},Vec{d.y,d.x},toWall*.5f+8,30,58,true});
                    dangers.push_back({q,{},Vec{-d.y,-d.x},toWall*.5f+8,30,58,true});
                }
            }
            if(u.type==81 && u.state==8){
                dangers.push_back({u.pos,u.vel*.1f,{},60,0,100,false,182});
            }
            if(u.type==81 && u.state==9){
                if(pursuit.n<2)pursuit.pursuers[pursuit.n++]={u.pos,u.vel};
                for(auto& a:dangers)if(!a.beam && (a.pos-u.pos).len2()<1 && a.radius==37)a.end=4;
                Vec away=v.player.pos-u.pos;
                evade=evade+away*(150.f/max(3000.f,away.len2()));
                chase=true;
            }
            if(u.type==84 && u.variant==0 && u.coll>=2){
                body=true;
                devil=u.pos;
                side=v.player.pos.x<devil.x?-1:1;
                // The hands fan bullets outwards. Both hand attacks leave
                // an inner firing lane clear, even near the room boundary.
                if(u.state==8){
                    for(auto& a:dangers)if(a.radius==21)a.radius=17;
                }
                if(u.state==10 || u.state==11){
                    sweeping=true;
                    for(auto& a:dangers)if(!a.beam && a.radius==53 && (a.pos-devil).len2()<1){
                        a.radius=44;a.vel=u.vel*.17f;
                    }
                }
            }
            if(u.type==84 && u.variant==10){
                stomping=true;
                // A shadow locks onto the floor almost a second before impact.
                // Get outside the stomp and any nearby leech blast by then.
                if(u.state==7 && u.age<76){
                    if(footCount<2)feet[footCount++]=u;
                    int delay=max(0,2*(24-u.age));
                    if(u.age<=26){
                        int hit=2*(26-u.age);
                        dangers.push_back({u.pos,{}, {},161.f,hit,hit+3});
                    }
                    if(u.age<=33)dangers.push_back({u.pos,{}, {},131.f,delay,delay+15});
                    dangers.push_back({u.pos,{}, {},79.f,delay,max(0,2*(76-u.age))});
                }else if(u.coll>=2){
                    dangers.push_back({u.pos,{}, {},80,0,42});
                }
            }
            if(u.type==55 && u.variant==1){
                dangers.push_back({u.pos,u.vel*.46f,{},u.radius+26,0,100,false,126});
            }
        }
        if(stomping){
            for(const auto& u:v.entities)if(u.type==55 && u.variant==1){
                Vec approach=u.vel*.5f;
                // A foot can kill a leech on impact. Keep away from the
                // predicted explosion centre when the stomp is due.
                for(int i=0;i<footCount;i++){
                    const Unit& f=feet[i];
                    int eta=2*(26-f.age);
                    if(eta<0 || eta>40)continue;
                    Vec impact=u.pos+approach*float(eta);
                    if((impact-f.pos).length()<119)
                        dangers.push_back({u.pos,approach,{},103,max(0,eta-2),eta+3});
                }
                if(u.state==8){
                    Vec dir=std::abs(approach.x)>std::abs(approach.y)?
                        Vec{approach.x<0?-1.f:1.f,0}:Vec{0,approach.y<0?-1.f:1.f};
                    dangers.push_back({u.pos,approach*.55f+dir*3.3f,{},54,0,26});
                }
                dangers.push_back({u.pos,approach,{},u.hp<=7?81.f:49.f,0,28});
            }
        }
        if(chase && runDirection(v.player.pos).dot(evade)<-1.8f)orbit=-orbit;
    }
    int aim(const View& v)const override{
        if(v.frame>=284 && v.frame<300 && !target.type)return 1;
        int key=Pilot::aim(v);
        if(stomping){
            float bestAim=80;
            for(auto& u:v.entities)if(u.type==84 && u.variant==10 && (u.coll>=2 || u.state==7)){
                Vec d=u.pos-v.player.pos;
                if(!u.coll && (26-u.age)*2>(d.length()-35)*.19f)continue;
                for(int k=1;k<=4;k++){
                    float err=miss(v.player,d,k);
                    if(err<bestAim){key=k;bestAim=err;}
                }
            }
        }
        // Do not shoot a leech when its death blast would reach Isaac.
        for(const auto& u:v.entities)if(u.type==55 && u.variant==1 && u.hp<=7){
            Vec delta=u.pos-v.player.pos;
            if(delta.length()<95 && delta.dot(dirs[key])>0 && miss(v.player,delta,key,u.vel*.5f)<40)
                return 0;
        }
        return key;
    }
};
}
