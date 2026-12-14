#pragma once
#include "pilot.hpp"
#include <cstdio>

namespace heart {
// A still-solid enemy at zero or negative HP can keep attacking
// until another hit. Never change the observed health to account for it.
inline bool solidEnemy(const Unit& u){
    return u.type>=10 && u.type<1000 && u.coll>=2;
}
struct WrathBombs {
    std::vector<std::uintptr_t> active,now;
    bool check(const View& v,FILE* log){
        now.clear();
        for(auto& b:v.entities)if(b.type==4){
            if(b.variant==3 || b.variant==4)continue;
            if(b.variant!=0 || !b.token)return false;
            if(std::find(active.begin(),active.end(),b.token)==active.end()){
                bool fromWrath=false;
                for(auto& u:v.entities)if(u.type==48 && !u.variant &&
                   (b.pos-u.pos).len2()<sq(38) && (b.pos-v.player.pos).len2()>sq(34))
                    fromWrath=true;
                if(!fromWrath)return false;
                fprintf(log,"WRATH_BOMB frame=%d x=%.0f y=%.0f player=%.0f,%.0f\n",
                        v.frame,b.pos.x,b.pos.y,v.player.pos.x,v.player.pos.y);
            }
            now.push_back(b.token);
        }
        now.swap(active);
        return true;
    }
};
struct MegaFight {
    int phase=0, state=-1, adds=0;
    float hp=0,handHP=0,waveHP=0;
    bool started=false,skull=false,defeated=false;
    void update(const View& v,FILE* log,int count){
        bool first=false,second=false;
        int old=phase;
        handHP=waveHP=0;adds=0;state=-1;
        for(auto& u:v.entities){
            if(u.type==274 || u.type==275){
                if(u.variant){handHP+=max(0.f,u.hp);continue;}
                first|=u.type==274;second|=u.type==275;
                if(u.type==274 && !started){
                    fprintf(log,"MEGA form=1 frame=%d hp=%.1f\n",v.frame,u.hp);
                    started=true;
                }
                if(u.type==275 && !skull){
                    fprintf(log,"MEGA form=2 frame=%d hp=%.1f\n",v.frame,u.hp);
                    skull=true;
                }
                if(!skull || u.type==275){
                    state=u.state*10+u.coll;hp=max(0.f,u.hp);
                }
            }else if(solidEnemy(u)){
                adds++;waveHP+=max(0.f,u.hp);
            }
        }
        if(skull)phase=3;
        else if(started)phase=adds?2:1;
        if(skull && (!second || !hp) && !first && count==0){defeated=true;hp=0;}
        if(phase!=old)fprintf(log,"FORM %d frame=%d hp=%.1f\n",phase,v.frame,hp);
    }
};

struct MegaPilot : Pilot {
    bool targetable(const Unit& u)const override{return solidEnemy(u);}
    bool striking=false, blast=false;
    int retreat=-1,lobUntil=-1;
    struct Lob {Vec pos,speed;int birth;};
    std::vector<Lob> lobs;
    // Associate each ball at spawn with Pestilence. Famine's spread has
    // overlapping speeds but is safe to thread between individual shots.
    void traceLobs(const View& v){
        std::vector<Lob> next;
        const Unit* pest=nullptr;
        for(auto& u:v.entities)if(u.type==64)pest=&u;
        if(!pest && lobs.empty())return;
        for(auto& u:v.entities)if(u.type==9){
            int birth=v.frame;
            bool tracked=pest && pest->state==8 &&
                         (u.pos-pest->pos).len2()<=sq(14);
            for(auto& old:lobs)
                if((old.speed-u.vel).len2()<.0001f && (old.pos-u.pos).len2()<sq(16)){tracked=true;birth=old.birth;}
            if(!tracked)continue;
            next.push_back({u.pos,u.vel,birth});
            Vec dir=u.vel*(1/max(1.f,u.vel.length()));
            Vec q=v.player.pos-u.pos;
            float ahead=q.dot(dir);
            dangers.push_back({u.pos,u.vel*.5f,{},86,birth+32-v.frame,100});
            // Begin sidestepping the flight path well before it reaches
            // the player. Prefer the side with enough room to continue.
            if(ahead>0 && ahead<310){
                Vec side={-dir.y,dir.x};
                float prefer=side.dot(v.player.pos-Vec{320,520});
                if(std::abs(prefer)<100)prefer=-side.dot(q);
                if(prefer>0)side=side*(-1.f);
                float d=side.dot(q);
                if(d>-12 && d<94)avoid.push_back({u.pos,side});
            }
        }
        lobs.swap(next);
    }
    std::vector<Body> avoid;
    int blastFrame=-1000,side=1;
    Vec shelter{};
    Vec escape{};
    bool hunter=false,swarm=false;
    int scatter=-1;
    Vec corner{};
    // War drops bombs in a tight group. The first blast pushes the
    // others outwards, far beyond their original damage radii.
    void disperse(const View& v){
        bool air=false,bomb=false;
        for(const auto& u:v.entities){
            if(u.type==65 && !u.variant && u.state==6)air=true;
            if(u.type==4 && u.variant==3)bomb=true;
        }
        if((!air && v.frame>scatter) || !bomb)return;
        float best=-1e8f;
        for(float x:{116.f,524.f})for(float y:{415.f,568.f,645.f}){
            Vec p{x,y};
            float cost=.26f*(v.player.pos-p).length()+.16f*(corner-p).length();
            float clearance=500;
            for(const auto& u:v.entities){
                if(u.type==4 && u.variant==3){
                    float d=(p-u.pos).length();
                    clearance=min(clearance,d);
                    cost+=1.6f*max(0.f,180-d);
                }
                if(u.type>=10 && u.type<274 && u.coll>=2)
                    cost+=1.1f*max(0.f,138-(p-u.pos-u.vel*8).length());
            }
            float score=min(315.f,clearance)-cost;
            if(score>best){best=score;corner=p;}
        }
        scatter=v.frame+7;
    }
    Vec trailBomb{};
    bool returning=false;
    Unit hands[2]{};
    Vec heading{};
    static Vec headingOf(const Unit& u){
        // A charging knight only looks along one of the four axes.
        if(std::abs(u.vel.x)>std::abs(u.vel.y))return dirs[u.vel.x<0?1:2];
        return dirs[u.vel.y<0?3:4];
    }
    void chooseKnight(const View& v){
        if(target.type!=41 || sprint)return;
        float best=1e9;
        for(const auto& u:v.entities)if(u.type==41 && solidEnemy(u)){
            Vec d=v.player.pos-u.pos;
            Vec front=headingOf(u);
            float lane=std::abs(front.y*d.x-front.x*d.y);
            float score=d.length()+.38f*lane+u.hp*1.2f;
            if(d.dot(front)<-32)score-=118;
            if(d.dot(front)>24)score+=60;
            if(score<best){target=u;heading=front;best=score;}
        }
    }
    float flankKnight(Body b,int t)const{
        Vec forward=heading;
        Vec normal={-forward.y,forward.x};
        Vec d=b.pos-target.pos-target.vel*(.5f*t);
        float ahead=d.dot(forward),offset=std::abs(d.dot(normal));
        float edge=min(min(b.pos.x-70,570-b.pos.x),min(b.pos.y-top,bottom-b.pos.y));
        float penalty=.005f*sq(max(0.f,28-edge));
        // Cut across the lane behind the knight once it passes. When
        // approaching head-on, first create enough lateral separation.
        float trail=std::clamp((ahead+84)*.014f,0.f,1.f);
        float gap=trail*81;
        float lateral=std::abs(offset-gap);
        float alignment=std::abs(ahead+105);
        return penalty+.09f*alignment+.17f*lateral+.035f*b.vel.len2()+
            .004f*sq(max(0.f,gap-offset));
    }
    std::vector<Unit> charges;
    bool riders=false,blades=false,pair=false;
    struct Timed {std::uintptr_t token; int born;};
    std::vector<Timed> known,present;
    // A troll bomb can be passed early in its fuse. Super Lust's trail
    // is already fading by the time Isaac completes a lap.
    int seenFor(const Unit& u,int frame){
        int first=frame;
        for(auto& entry:known)if(entry.token==u.token){first=entry.born;break;}
        present.push_back({u.token,first});
        return frame-first;
    }
    bool sprint=false,lastFragment=false;
    bool readyLust=false;
    int lureUntil=-1;
    int orbit=1;
    Unit chaser{};
    Vec track(Vec pos)const{
        // Leave enough time for the blood on the previous lap to fade.
        // A tight chase around one side of the room creates a closed ring.
        bool blood=chaser.type==47;
        // Regular Lust can run under the fists during their slams.
        // Keep the upper arc of that chase away from the pit.
        bool fists=blood && !chaser.variant;
        Vec d=pos-Vec{std::clamp(pos.x,blood?220.f:231.f,blood?420.f:409.f),fists?561.f:520.f};
        float dist=d.length();
        Vec normal=dist<1?Vec{0,1}:d*(1.f/dist);
        Vec goal=Vec{-normal.y,normal.x}*float(orbit)+normal*std::clamp(((fists?99.f:blood?146.f:132.f)-dist)*.023f,-1.3f,1.3f);
        return goal*(4.35f/goal.length());
    }
    void chase(const View& v){
        bool prior=sprint;
        sprint=false;
        readyLust=false;
        for(auto& u:v.entities)if(u.type==47 && u.variant){
            // Draw the first strip up the left edge first, so it will
            // have disappeared before completing the first lap.
            if(u.state==1)lureUntil=v.frame+33;
            if(v.frame<=lureUntil){readyLust=true;return;}
        }
        for(auto& u:v.entities){
            if(!solidEnemy(u))continue;
            if((u.type==65 && u.variant==10 && u.state==4) || (u.type==47 && u.state!=1)){
                chaser=u;sprint=true;
            }
        }
        if(!sprint)return;
        Vec delta=v.player.pos-chaser.pos;
        Vec travel=track(v.player.pos+v.player.vel*6);
        if(!prior){
            Vec preferred=delta+v.player.vel*21-chaser.vel*7;
            if(preferred.dot(travel)<0)orbit*=-1;
            if(chaser.type==47 && chaser.variant && v.player.pos.y<447 && v.player.pos.x<391)orbit=1;
        }else if(chaser.type!=47 && delta.dot(travel)<-220 && v.player.vel.dot(travel)<3)orbit*=-1;
    }
    float runCost(Body b,int t)const{
        Vec travel=track(b.pos+b.vel*7);
        float dist=(b.pos-chaser.pos-chaser.vel*(.31f*t)).length();
        if(chaser.type==47){
            float straight=std::clamp(b.pos.x,220.f,420.f);
            float inset=(b.pos-Vec{straight,chaser.variant?520.f:561.f}).length();
            return 1.8f*(b.vel-travel).len2()+4.0f*sq(4.3f-b.vel.length())+
                   .017f*sq(max(0.f,(chaser.variant?128:85)-inset))+.006f*sq(max(0.f,94-dist));
        }
        return .86f*(b.vel-travel).len2()+2.f*sq(4.35f-b.vel.length())+
               .007f*sq(max(0.f,118-dist));
    }
    // War and the loose horse cross a room faster than Isaac can
    // accelerate sideways. Keep the vertical lane clear ahead of them.
    float horseCost(Vec p,int t)const{
        float penalty=.003f*sq(max(0.f,131-std::min(p.x-70,570-p.x)));
        float edge=min(p.x-70,min(570-p.x,min(p.y-350,690-p.y)));
        penalty+=(blades?.008f:.004f)*sq(max(0.f,(blades?101:70)-edge));
        for(auto& a:charges){
            Vec d=p-a.pos;
            if(std::abs(a.vel.x)>5 && d.x*std::copysign(1.f,a.vel.x)<-62)continue;
            float close=std::clamp((385-std::abs(d.x)+6*t)/154.f,0.f,1.f);
            float dy=std::abs(d.y-a.vel.y*min(t,8)*.38f);
            if((a.pos.y<409 && p.y<a.pos.y+15 && a.pos.y>=350) ||
               (a.pos.y>631 && p.y>a.pos.y-15 && a.pos.y<=690)){
                dy=(a.pos.y<409?1:-1)*d.y;
            }
            float gap=a.type==65?91:78;
            penalty+=close*.008f*sq(max(0.f,gap-dy));
        }
        return penalty;
    }
    // While the fists alternate, keep to the lip of the pit. A fist
    // lifts again before the opposite one lands. Do not extend its
    // velocity through the next half of the attack.
    float gapCenter(int t)const{
        float bias=0;
        for(auto& hand:hands)if(hand.state==9){
            float age=hand.age+.5f*t;
            for(int impact:{18,50,82}){
                float w=std::clamp((13.f-std::abs(age-impact-1))*.13f,0.f,1.f);
                bias+=(hand.variant==1?1:-1)*w*24;
            }
        }
        return bias;
    }
    // The giant laser fires 72 display frames after the mouth opens.
    // Leave room for both the full width and the solid stationary hand.
    void laser(const View& v, const Unit& head){
        if(!blast){
            auto dx=v.player.pos.x-head.pos.x;
            side=std::abs(dx)>40?(dx>0?1:-1):(head.pos.x<320?1:-1);
            blastFrame=v.frame;
        }
        blast=true;
        shelter={head.pos.x+side*133,483};
        int dt=blastFrame+69-v.frame;
        dangers.push_back({head.pos,head.vel*.35f,{0,1},104,dt,dt+96,true});
    }
    int fanStart=-1000;
    int turn=1;
    int gluttonyStart=-1000;
    int lane=1;
    // Uriel's five-way fan targets Isaac on release. Build up lateral
    // speed before the shot and keep crossing until the fan passes.
    void angel(const Unit& u,const View& v){
        if(u.state==8 && u.age<=27 && v.frame-fanStart>90){
            fanStart=v.frame-2*u.age;
            Vec p=v.player.pos+v.player.vel*4;
            Vec q=p-u.pos;
            Vec tangent={-q.y,q.x};
            turn=tangent.dot(Vec{320,520}-p)<0?-1:1;
        }
        // The second angel extends each beam through the opposite side
        // of the room. The state timer restarts just before the flash.
        if(u.state==9 || u.state==10){
            bool cross=u.state==9;
            for(int j=cross?1:5;j<=(cross?4:8);j++){
                if(u.type==271 && dirs[j].y!=1)continue;
                dangers.push_back({u.pos+u.vel*2.5f,{},dirs[j]*(cross?1.f:.707107f),36,0,70,true});
            }
        }
    }
    std::vector<std::uintptr_t> sloth;
    struct Block { Vec center; int until; };
    std::vector<Block> blocks;
    Body previous{};
    // Solid piles left on the grid by summons are absent from the
    // dynamic enemy list. Infer the impacted tile from the stopped axis.
    void walls(const View& v){
        Vec p=v.player.pos,dir=dirs[lastMove];
        auto tile=[&](Vec center){
            for(auto& b:blocks)if((b.center-center).len2()<sq(22)){b.until=v.frame+1600;return;}
            blocks.push_back({center,v.frame+1600});
        };
        auto hit=[](float x,float push,float dx,float speed){
            return push!=0 && std::abs(dx)<.03f && std::abs(speed)<.1f &&
                   std::abs(std::remainder(x+30*push,40.f))<.04f;
        };
        if(p.x>71 && p.x<569 && hit(p.x,dir.x,p.x-previous.pos.x,v.player.vel.x))
            tile({p.x+30*dir.x,std::round(p.y/40)*40});
        if(p.y>351 && p.y<689 && hit(p.y,dir.y,p.y-previous.pos.y,v.player.vel.y))
            tile({std::round(p.x/40)*40,p.y+30*dir.y});
        previous=v.player;
        blocks.erase(std::remove_if(blocks.begin(),blocks.end(),[&](const Block& b){
            return b.until<v.frame || (b.center-p).len2()<sq(23);
        }),blocks.end());
        for(auto& b:blocks)if((b.center-p).len2()<sq(255))
            dangers.push_back({b.center,{},{},36});
    }
    void sense(const View& v)override{
        Pilot::sense(v);
        walls(v);
        striking=riders=blades=pair=returning=hunter=swarm=false;
        int fragments=0;
        for(auto& u:v.entities)if(u.type==51 && solidEnemy(u))fragments++;
        swarm=fragments>=4;
        lastFragment=fragments==1 && target.type==51 && target.variant==31;
        if(swarm)for(auto& a:dangers)if(a.margin && a.radius==36){
            a.radius=32;a.margin=76;a.vel=a.vel*1.12f;
        }
        present.clear();
        charges.clear();
        hands[0]=hands[1]={};
        for(auto& u:v.entities)if(u.type==274 && u.state==9 && (u.variant==1 || u.variant==2)){
            hands[u.variant-1]=u;
            striking=true;
        }
        if(striking)for(auto& a:dangers)if(a.radius==68 && a.margin==102){
            a.radius=57;
            a.end=6;
        }
        bool charging=false;
        // Sloth lobs slow explosive shots among much faster red bullets.
        // These can detonate before reaching the player.
        bool lobber=false;
        for(auto& u:v.entities)if(u.type==46 || u.type==64)lobber=true;
        if(lobber)lobUntil=v.frame+95;
        // Sloth launches a pair of explosive projectiles. The second
        // can be faster than ordinary shots from other sins.
        if(lobber || !sloth.empty()){
            std::vector<std::uintptr_t> active;
            for(auto& u:v.entities)if(u.type==9){
                bool tracked=std::find(sloth.begin(),sloth.end(),u.token)!=sloth.end();
                for(auto& e:v.entities)if(e.type==46 && e.state==9 && (e.pos-u.pos).len2()<sq(16))tracked=true;
                if(tracked){
                    active.push_back(u.token);
                    dangers.push_back({u.pos,u.vel*.5f,{},94,0,70,false,110});
                }
            }
            sloth.swap(active);
        }
        avoid.clear();
        traceLobs(v);
        chase(v);
        disperse(v);
        for(auto& a:dangers)if(a.radius<24)a.radius+=2;
        for(auto& u:v.entities){
            if((u.type==274 || u.type==275) && !u.variant && solidEnemy(u)){
                target=u;focus=u.type;
                if(u.type==274 && u.state==8){laser(v,u);charging=true;}
            }
            if(u.type==274 && !u.variant && u.state==12)returning=true;
            if(u.type==63 && u.state==9){
                // In head form the three-shot fan leaves no usable gap
                // at close range, even when Pestilence is the target.
                dangers.push_back({u.pos,u.vel*.4f,{},67,0,48,false,165});
            }
            if(u.type==63 && u.state==8){
                charges.push_back(u);
                dangers.push_back({u.pos,u.vel*.5f,{},61});
            }
            if(u.type==48 && sprint && chaser.type==47){
                for(auto& a:dangers)if((a.pos-u.pos).len2()<.1f){
                    a.radius=min(a.radius,34.f);
                    a.end=24;
                }
            }
            // Greed fires a four-wide volley along the dominant axis.
            // Leave the opening in front of him during the windup.
            if(u.type==50 && u.state==8 && u.age<13){
                Vec delta=v.player.pos-u.pos;
                Vec axis=std::abs(delta.x)>std::abs(delta.y)?
                    Vec{std::copysign(1.f,delta.x),0}:Vec{0,std::copysign(1.f,delta.y)};
                int delay=2*(6-u.age);
                for(float slope:{-.41f,-.145f,.145f,.41f}){
                    Vec speed=(axis+Vec{-axis.y,axis.x}*slope)*5.6f;
                    dangers.push_back({u.pos-speed*delay,speed,{},23,delay,delay+34});
                }
            }
            if(u.type==50 && u.variant==1)
                dangers.push_back({u.pos,u.vel*.4f,{},69,0,40,false,160});
            if(u.type==49 && u.variant==1 && u.state==8){
                // Eight directions at speed 8, appearing about 15 ticks
                // into the windup. Stay outside the narrow inner gaps.
                float until=2.f*(15-u.age);
                if(until>=-8){
                    dangers.push_back({u.pos,{},{},81,0,24,false,133});
                    for(int j=1;j<=8;j++){
                        Vec vel=dirs[j]*(j<=4?4.f:2.828427f);
                        dangers.push_back({u.pos-vel*until,vel,{},22,int(until),32});
                    }
                }
            }
            if(u.type==49 && u.state==9){
                int dt=2*(30-u.age);
                // The axis is locked at the start, even if Isaac crosses
                // the room before the two opposite beams appear.
                if(v.frame-gluttonyStart>135 || u.age==0){
                    gluttonyStart=v.frame;
                    Vec q=v.player.pos-u.pos;
                    lane=std::abs(q.x)>std::abs(q.y)?1:3;
                }
                for(int j=lane;j<lane+2;j++)dangers.push_back({u.pos,{},dirs[j],38,dt-4,65,true});
            }
            if(u.type==49 && !u.variant && u.state==8)
                for(int j=1;j<=4;j++)dangers.push_back({u.pos,{},dirs[j],34,0,80,true});
            if(u.type==271 || u.type==272)angel(u,v);
            if(u.type==4){
                int age=seenFor(u,v.frame);
                int dt=114-age;
                bool homing=u.variant==4;
                if(homing && !sprint){
                    hunter=true;trailBomb=u.pos;
                    // Leave time to circle a homing bomb rather than
                    // forcing Isaac to retreat into a corner at spawn.
                    dangers.push_back({u.pos,u.vel*.46f,{},63,0,70,false,149});
                    dangers.push_back({u.pos,u.vel*.42f,{},110,dt-32,70,false,122});
                }
                dangers.push_back({u.pos,u.vel*.43f,{},homing?35.f:32.f});
                dangers.push_back({u.pos,u.vel*.37f,{},homing?103.f:96.f,dt-10,100});
                if(!homing && u.vel.len2()>9)
                    dangers.push_back({u.pos+u.vel*3.5f,{},{},98,dt-6,100});
                if(!homing && !sprint)
                    dangers.push_back({u.pos,u.vel*.24f,{},70,dt-58,100});
            }
            if(u.type==9 && v.frame<=lobUntil && u.vel.len2()<sq(5.5f))
                dangers.push_back({u.pos,u.vel*.5f,{},84,0,60,false,100});
            // Creep lasts for hundreds of frames after a lob. The
            // radius of the impact pool is larger than the trail.
            if(u.type==1000 && u.variant==22){
                int age=seenFor(u,v.frame);
                if((u.pos-v.player.pos).len2()<sq(253))
                    dangers.push_back({u.pos,{},{},u.radius+9,0,max(0,247-age)});
            }
            if(u.type==1000 && (u.variant==23 || u.variant==24) &&
                    (u.pos-v.player.pos).len2()<sq(195))
                dangers.push_back({u.pos,{},{},u.radius+16});
            if(u.type==19 && u.variant==1)
                dangers.push_back({u.pos,u.vel*.42f,{},92});
            if(u.type==52 && u.state==8){
                int dt=2*(20-u.age);
                for(int k:{5,6,7,8})
                    dangers.push_back({u.pos,{},dirs[k]*.707107f,29,dt-4,dt+38,true});
            }
            if(u.type>=10 && u.type<274 && solidEnemy(u) && u.type!=41 && u.type!=66 && !(u.type==51 && swarm) && !(sprint && u.type==48))
                dangers.push_back({u.pos,u.vel*.37f,{},u.radius+34,0,60,false,99});
            // The alternating fists lift out of collision before falling.
            // Project their landing even while they are above Isaac.
            if(u.type==274 && u.variant && u.state==8 && u.age<33){
                int dt=2*(32-u.age);
                dangers.push_back({u.pos,u.vel*.5f,{},99,dt-5,dt+15});
                // Hold outside the advancing shockwave until its final ring.
                // The impact follows Isaac's location at the start
                // of the tell. A fixed retreat depth fails on chained slams.
                retreat=v.frame+dt+74;
                if(u.age<=1){
                    Vec p=v.player.pos;
                    if(p.y<520)escape={p.x,min(680.f,p.y+226)};
                    else escape={p.x+(p.x<320?225:-225),p.y};
                }
                if(u.age>20 && escape.y>600)escape.y=min(680.f,max(escape.y,u.pos.y+213));
                if(u.age>=24){
                    Vec d=v.player.pos-u.pos;
                    Vec leave=v.player.pos+(d+v.player.vel*4)*1.6f;
                    leave.x=std::clamp(leave.x,80.f,560.f);
                    leave.y=std::clamp(leave.y,355.f,680.f);
                    if((escape-u.pos).length()<188 && (leave-u.pos).length()>(escape-u.pos).length())escape=leave;
                }
            }
            if(u.type==274 && u.variant && u.state==8 && u.age>=26 && u.age<=63){
                int dt=(32-u.age)*2;
                // The landing sends out a series of growing shock waves.
                for(int depth:{6,18,30,42,52})
                    dangers.push_back({u.pos+u.vel*.38f*max(0,dt),{},{},89.f+1.89f*depth,dt+depth-4,dt+depth+12});
            }
            if(u.type==274 && u.variant && u.state==9){
                striking=true;
                for(int impact:{18,50,82}){
                    int dt=2*(impact-u.age);
                    if(dt<=0 || dt>26)continue;
                    float side=u.variant==1?-1:1;
                    float x=u.pos.x+u.vel.x*std::min(dt*.47f,6.f);
                    if(dt>14)x-=side*std::max(0.f,dt-16.f)*1.5f;
                    dangers.push_back({{x,360},{},{},68,dt-2,dt+12});
                }
            }
            if(u.type==63 || u.type==64)pair=true;
            if(u.type==65 || u.type==66)riders=true;
            if(u.type==66 && u.variant==10){
                blades=true;
                if(u.state==4 && u.vel.len2()>1){
                    Vec dir=u.vel*(1/u.vel.length());
                    dangers.push_back({u.pos,u.vel*.50f+dir*.90f,{},52});
                    // The blades accelerate on approach. Steer out of
                    // the lane before a tear can deflect the near tip.
                    float speed=u.vel.length();
                    float t=std::clamp((v.player.pos-u.pos).dot(dir)/max(1.f,speed),2.f,16.f);
                    float accel=max(.07f,.69f-.024f*speed);
                    Vec sweep=u.vel+dir*(accel*t*.5f);
                    if(speed<12 && u.age>26){
                        Vec intercept=v.player.pos+v.player.vel*7-u.pos;
                        sweep=u.vel*(1-.013f*t)+intercept*(.26f*t/max(1.f,intercept.length()));
                    }
                    dangers.push_back({u.pos,sweep*.5f,{},60,0,37,false,124});
                }
            }
            if((u.type==65 && u.state==9) || (u.type==66 && u.variant==20)){
                charges.push_back(u);
                dangers.push_back({u.pos,u.vel*.49f,{},58});
            }
            if(u.type==66 && u.variant==30 && u.state==12 && u.age<=16)
                dangers.push_back({u.pos,u.vel*.25f,{},92,0,(17-u.age)*2});
            if(u.type==66 && !u.variant && u.state==6)
                dangers.push_back({u.pos,{},{u.pos.x<320?1.f:-1.f,0},88,0,100,true});

            if((!striking || sprint) && u.type==1000 && u.variant==62 && (u.pos-v.player.pos).len2()<sq(130))
                dangers.push_back({u.pos,{},{},26});
        }
        known.swap(present);
        if(!charging)blast=false;
        if(pair && target.type!=274){
            for(auto& u:v.entities)if(u.type==64 && solidEnemy(u) && (u.pos-v.player.pos).len2()<sq(285)){
                target=u;focus=u.type;
            }
        }
        if(swarm && target.type==51){
            float best=1e6;
            // Eliminate small pieces before splitting another large one.
            for(const auto& u:v.entities)if(u.type==51 && solidEnemy(u)){
                float score=scoreTarget(u,v.player)-4*u.variant+1.7f*u.hp;
                if(score<best){target=u;best=score;}
            }
        }
        if(riders){
            float best=1000;
            for(auto& u:v.entities){
                if(u.type>=274 || !solidEnemy(u))continue;
                float score=scoreTarget(u,v.player);
                if(u.type==66 && (u.variant==30 || !u.variant))score-=210;
                if(u.type==65 && !u.variant)score+=u.state==9?180:100;
                if(u.type==66 && u.variant==20)score+=65;
                if(score<best){best=score;target=u;}
            }
            focus=target.type;
        }
    }
    // Track the transverse motion separately from the velocity reported
    // by the game. In the skull fight a projectile can oscillate by over
    // 30 room units even though its nominal heading is unchanged.
    struct PathSample {
        std::uintptr_t id;
        int n=0,frame=-1;
        Vec p{},v{};
        float sideways[12]{},spin=0;
    };
    struct Sample {Vec pos;float radius;};
    std::vector<PathSample> history,updated;
    std::array<std::vector<Sample>,21> skullPositions;
    static Vec rotate(Vec p,float c,float s){return {p.x*c-p.y*s,p.y*c+p.x*s};}
    static float cross(Vec a,Vec b){return a.x*b.y-a.y*b.x;}
    void forecast(const View& v){
        for(auto& list:skullPositions)list.clear();
        updated.clear();
        // One observation per logic tick. Keep the same sampling parity
        // when the game displays a stationary intermediate frame.
        for(const auto& u:v.entities){
            if(u.type!=9 || (u.pos-v.player.pos).len2()>sq(405))continue;
            PathSample a{u.token};
            for(auto& old:history)if(old.id==a.id && (u.pos-old.p).len2()<sq(35)){
                a=old;break;
            }
            if(a.frame<0 || v.frame-a.frame>=2){
                if(a.frame>=0){
                    Vec d=u.pos-a.p;
                    float spin=std::atan2(cross(a.v,u.vel),a.v.dot(u.vel));
                    a.spin=std::abs(spin)<.14f?spin:0;
                    a.sideways[a.n%12]=cross(u.vel,d)/max(1.f,u.vel.length());
                    a.n++;
                }
                a.frame=v.frame;a.p=u.pos;a.v=u.vel;
            }
            updated.push_back(a);
            if((u.pos-v.player.pos).len2()>sq(320))continue;
            // Least-squares fit of the last 12 lateral steps to the
            // 30-tick oscillation. Zero amplitude gives an ordinary arc.
            constexpr float w=3.14159265f/15;
            float cc=0,ss=0,cs=0,cy=0,sy=0;
            for(int j=0;j<min(12,a.n);j++){
                float r=a.sideways[(a.n-1-j)%12];
                float c=std::cos(w*j),s=-std::sin(w*j);
                cc+=c*c;ss+=s*s;cs+=c*s;cy+=c*r;sy+=s*r;
            }
            float x=0,y=0,det=cc*ss-cs*cs;
            if(a.n>=6 && det>1){
                x=(cy*ss-sy*cs)/det;y=(sy*cc-cy*cs)/det;
                if(x*x+y*y<.09f || x*x+y*y>140)x=y=0;
            }
            float c=std::cos(a.spin),s=std::sin(a.spin);
            Vec p=u.pos,vel=u.vel;
            for(int j=1;j<=20;j++){
                float wave=(x*std::cos(j*w)+y*std::sin(j*w))*(1+j*.007f);
                vel=rotate(vel,c,s);
                p=p+vel+Vec{-vel.y,vel.x}*(wave/max(1.f,vel.length()));
                if((p-v.player.pos).len2()<sq(52+9.f*j))
                    skullPositions[j].push_back({p,u.radius+14.f+min(4.f,j*.23f)});
            }
        }
        updated.swap(history);
    }
    float skullRisk(Vec p,int t)const{
        float sum=0;
        for(auto& a:skullPositions[t/2]){
            float d2=(p-a.pos).len2();
            if(d2>=sq(a.radius+16))continue;
            float d=std::sqrt(d2)-a.radius;
            sum+=.034f*sq(16-d)+1.2f*sq(max(0.f,3-d));
            if(d<0)sum+=900-62*d;
        }
        return sum*max(.26f,1.f-.024f*t);
    }
    int elapsed=0;
    // At a corner a fast pursuer can cut off the short route. Compare
    // complete turns, including the delayed response of the pursuer.
    void sprintPath(Body b,Body pursuer,int depth,int first,float cost){
        static constexpr int steps[]={0,6,16,30,48};
        for(int m=1;m<=8;m++){
            int initial=depth?first:m;
            float c=cost;
            Body p=b,h=pursuer;
            for(int t=steps[depth]+2;t<=steps[depth+1];t+=2){
                p=advance(advance(p,dirs[m]),dirs[m]);
                h.pos=h.pos+h.vel;
                Vec d=p.pos-h.pos;
                bool blood=chaser.type==47;
                Vec lead=d+p.vel*(blood?0:5);
                h.vel=h.vel*(blood?.91f:.85f)+lead*((blood?1.01f:1.12f)/max(1.f,lead.length()));
                float dist=d.length();
                float gap=.012f*sq(max(0.f,98-dist))+.73f*sq(max(0.f,50-dist));
                if(blood)gap=.006f*sq(max(0.f,85-dist))+.94f*sq(max(0.f,43-dist));
                if(dist<(blood?31.f:38.f))gap+=2500;
                // Use the tear's knockback. Leave straight stretches
                // where the next tear can be fired back down the lane.
                if((elapsed+t)%22==0 && dist<210){
                    float off=min(std::abs(d.x),std::abs(d.y));
                    gap+=.40f*max(0.f,off-19);
                }
                float edge=min(p.pos.x-70,min(570-p.pos.x,min(p.pos.y-350,690-p.pos.y)));
                gap+=.022f*sq(max(0.f,(blood?20:35)-edge));
                float toCorner=min(p.pos.x-70,570-p.pos.x)+min(p.pos.y-350,690-p.pos.y);
                gap+=.009f*sq(max(0.f,(blood?70:105)-toCorner));
                c+=risk(p.pos,t)+(1-.014f*t)*(gap+runCost(p,t)+.18f*horseCost(p.pos,t));
                if(c>=best)break;
            }
            if(c>=best)continue;
            if(depth<3)sprintPath(p,h,depth+1,initial,c);
            else{best=c;chosen=initial;}
        }
    }
    // Look past the immediate dodge. In particular, an attractive
    // firing line beside two walls can leave no exit for the next lob.
    void ride(Body b,int frame,int depth,int first,float cost){
        static constexpr int steps[]={0,6,14,24,40};
        for(int m=0;m<=8;m++){
            int initial=depth?first:m;
            float c=cost;
            Body p=b;
            for(int t=steps[depth]+2;t<=steps[depth+1];t+=2){
                p=advance(advance(p,dirs[m]),dirs[m]);
                float x=min(p.pos.x-70,570-p.pos.x),y=min(p.pos.y-350,690-p.pos.y);
                float corner=.007f*sq(max(0.f,159-x-y))+.0035f*sq(max(0.f,62-min(x,y)));
                if(pair)corner+=.005f*sq(max(0.f,203-x-y));
                c+=risk(p.pos,t);
                if(target.type==275)c+=skullRisk(p.pos,t);
                if(c>=best)break;
                c+=(corner+position(p,t,frame)*.25f)*(1-t*.015f);
                if(c>=best)break;
            }
            if(c>=best)continue;
            if(depth<3)ride(p,frame,depth+1,initial,c);
            else{best=c;chosen=initial;}
        }
    }
    Keys decide(const View& v){
        sense(v);
        best=1e20f;chosen=0;
        chooseKnight(v);
        if(target.type==275){
            dangers.erase(std::remove_if(dangers.begin(),dangers.end(),[](const Threat& a){
                return !a.beam && a.margin==0 && a.radius<38;
            }),dangers.end());
            forecast(v);
        }
        if(sprint){
            for(auto& a:dangers)if((a.pos-chaser.pos).len2()<1 && a.margin){
                a.end=8;
                if(chaser.type==47)a.radius=min(a.radius,30.f);
            }
            elapsed=v.frame-shot;
            sprintPath(v.player,{chaser.pos,chaser.vel},0,0,0);
        }else if(riders || pair || hunter || swarm || target.type==271 || target.type==272 || target.type==275)ride(v.player,v.frame,0,0,0);
        else search(v.player,v.frame,0,0,0);
        lastMove=chosen;
        int fire=aim(v);
        if(target.type==41 && (v.player.pos-target.pos).dot(heading)<-28){
            if(heading.x)fire=heading.x<0?1:2;
            else fire=heading.y<0?3:4;
        }
        if(sprint){
            Vec d=chaser.pos-v.player.pos;
            if(d.length()<220){
                int back=std::abs(d.x)>std::abs(d.y)?(d.x<0?1:2):(d.y<0?3:4);
                if(miss(v.player,d,back,chaser.vel*.48f)<55)fire=back;
            }
        }
        return {chosen,fire};
    }
    float position(Body b,int t,int frame)const override{
        if(blast && frame+t-blastFrame<=162)
            return .27f*(b.pos-shelter).length()+.045f*b.vel.len2();
        if(frame<retreat && !striking)return .24f*(b.pos-escape).length();
        if(frame<=scatter)return .32f*(b.pos-corner).length()+.12f*horseCost(b.pos,t);
        // The next pair materializes at the two lower corners. Start
        // near the upper straight so Lust falls in behind on the turn.
        if(readyLust)return .47f*(b.pos-Vec{131,386}).length();
        if(target.type==41)return flankKnight(b,t);
        if(!target.type && returning)return .2f*(b.pos-Vec{320,506}).length()+.04f*b.vel.len2();
        if(!target.type)return .12f*(b.pos-Vec{320,420}).length()+.04f*b.vel.len2();
        if(target.type==274 || target.type==275){
            float x=target.pos.x+target.vel.x*t*.5f;
            if(target.type==275)
                return .105f*std::abs(b.pos.x-x)+.07f*std::abs(b.pos.y-457)+.035f*b.vel.len2();
            if(target.type==274 && target.state==9 && !striking)
                return .1f*std::abs(b.pos.x-x)+.10f*std::abs(b.pos.y-445)+.03f*b.vel.len2();
            if(striking){
                // The returning fist can overshoot toward the pit if the
                // previous slam started far below the lip. Bait it a little
                // lower during the lift, then return above the rocks.
                float y=350;
                for(const auto& h:hands)if(h.state==9){
                    float a=h.age+t*.5f;
                    if(h.variant==2 && a>24 && a<42 && h.pos.y>356)
                        y=max(y,350.f+21*std::clamp((9-std::abs(a-33))*.23f,0.f,1.f));
                }
                return .35f*std::abs(b.pos.x-x-gapCenter(t))+1.4f*std::abs(b.pos.y-y)+.03f*b.vel.len2();
            }
            return .15f*std::abs(b.pos.x-x)+.095f*std::abs(b.pos.y-368)+.04f*b.vel.len2();
        }
        float penalty=0;
        if(lastFragment)penalty+=.146f*(b.pos-Vec{161,396}).length();
        if(target.type==271 || target.type==272){
            int age=frame+t-fanStart;
            Vec d=b.pos-target.pos;
            if(age>=32 && age<=92){
                Vec tangent={-d.y,d.x};
                tangent=tangent*(4.35f*turn/max(1.f,d.length()));
                return 4.f*(b.vel-tangent).len2()+.009f*sq(max(0.f,133-d.length()));
            }
            penalty+=.08f*max(0.f,d.y+4)+.004f*sq(max(0.f,136-d.length()));
        }
        if(pair && !charges.empty())penalty+=horseCost(b.pos,t);
        if(swarm){
            // A fragment can bounce off the wall behind the player.
            float x=min(b.pos.x-70,570-b.pos.x);
            float y=min(b.pos.y-350,690-b.pos.y);
            penalty+=.0028f*sq(max(0.f,160-x-y))+.002f*sq(max(0.f,76-min(x,y)));
        }
        if(hunter){
            Vec q=b.pos-trailBomb;
            float edge=min(min(b.pos.x-70,570-b.pos.x),min(b.pos.y-top,bottom-b.pos.y));
            penalty+=.004f*sq(max(0.f,183-q.length()))+.005f*sq(max(0.f,79-edge));
        }
        if(target.type==48 && target.variant==1){
            penalty+=.003f*sq(max(0.f,212-(b.pos-target.pos).length()));
            if(hunter){
                float space=(b.pos-trailBomb).length();
                penalty+=.004f*sq(max(0.f,174-space));
            }
        }
        for(auto& a:avoid)penalty+=.0065f*sq(max(0.f,98-(b.pos-a.pos).dot(a.vel)));
        if(target.type==63 || target.type==64){
            penalty+=.002f*sq(max(0.f,163-(b.pos-target.pos).length()));
            penalty+=.004f*sq(max(0.f,114-std::min(b.pos.x-70,570-b.pos.x)))
                     +.004f*sq(max(0.f,100-std::min(b.pos.y-top,bottom-b.pos.y)));
        }
        return penalty+Pilot::position(b,t,frame)+(riders?horseCost(b.pos,t):0);
    }
};
}
