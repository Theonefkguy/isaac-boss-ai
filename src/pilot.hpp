#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// One decision per display frame. Positions are room units. Entity velocities
// are per logic tick (two display frames), Isaac's velocity per display frame.
namespace heart {
using std::min;
using std::max;
struct Vec {
    float x=0,y=0;
    Vec operator+(Vec b)const{return {x+b.x,y+b.y};}
    Vec operator-(Vec b)const{return {x-b.x,y-b.y};}
    Vec operator*(float s)const{return {x*s,y*s};}
    float dot(Vec b)const{return x*b.x+y*b.y;}
    float len2()const{return dot(*this);}
    float length()const{return std::sqrt(len2());}
};
struct Body {Vec pos,vel;};
struct Unit {
    int type,variant,state,age,coll;
    Vec pos,vel;
    float radius,hp,damage,angle;
    std::uintptr_t token=0;
};
struct View {
    Body player;
    int frame=0;
    std::vector<Unit> entities;
};
struct Keys {int move=0,fire=0;};
constexpr Vec dirs[]={{0,0},{-1,0},{1,0},{0,-1},{0,1},{-1,-1},{1,-1},{-1,1},{1,1}};
constexpr float rad=0.01745329252f;
inline float sq(float v){return v*v;}

struct Threat {
    Vec pos,vel,ray;
    float radius;
    int start=0,end=100;
    bool beam=false;
    float margin=0;
};
struct Pilot {
#if MEGA
    static constexpr float top=350, bottom=690;
#else
    static constexpr float top=150, bottom=410;
#endif
    std::vector<Threat> dangers;
    Unit target{};
    bool adds=false, barrage=false;
    int flank=0;
    int lastMove=0,focus=0;
    float best=0;
    int chosen=0;
    int shot=-100;
    float scoreTarget(const Unit& u,Body p)const{
        Vec d=u.pos-p.pos;
        float score=d.length()+std::min(std::abs(d.x),std::abs(d.y))*.4f;
        if(u.type==60) score-=600;
        if(u.type==78) score+=barrage?-460:420;
        if(u.type==216 && u.variant==1)score+=200;
        if(u.type==focus)score-=25;
        return score;
    }
    virtual bool targetable(const Unit& u)const{return u.hp>0;}
    virtual void sense(const View& v) {
        dangers.clear();
        adds=false;
        target=Unit{};
        barrage=false;
        for(const auto& enemy:v.entities)
            if(enemy.type==78 && enemy.variant==0 && enemy.coll>=2 && enemy.hp<913)
                barrage=true;
        // A spiral near its origin has no gap wide enough for Isaac. Approach
        // the wider horizontal firing lane before the next spiral arrives.
        auto x=v.player.pos.x;
        if(!barrage || !flank || (x-320)*flank < -72)flank=x<320?-1:1;
        float priority=1e6;
        for(auto& u:v.entities){
            if(u.type==9){
                if((u.pos-v.player.pos).length()<270)
                    dangers.push_back({u.pos,u.vel*.5f,{},u.radius+12});
            }
            if(u.type==7 || (u.type==60 && u.state==8 && u.age<=13)){
                float a=u.angle*rad;
                int delay=u.type==7?0:(10-u.age)*2;
                dangers.push_back({u.pos,{},{std::cos(a),std::sin(a)},22,delay-2,delay+8,true});
            }
            if(u.type<10 || u.type>=1000 || (u.type==78 && u.variant!=0))continue;
            if(u.type==78 && !u.coll) {
                // Guts shower the top middle of the room while the heart is raised.
                dangers.push_back({{320,160},{},{},67});
            }
            if(u.type!=78 && u.coll>=2)adds=true;
            // Globins remain solid while collapsing into their regenerating form.
            if(!targetable(u)){
                if(u.coll>=2 && u.radius>0)
                    dangers.push_back({u.pos,u.vel*.40f,{},u.radius+19});
                continue;
            }
            if(u.coll<2 && u.type!=60)continue;
            float score=scoreTarget(u,v.player);
            if(score<priority){priority=score;target=u;}
            bool fixed=u.type==60 || u.type==78;
            // The Swinger can sweep a ~100-unit arc faster than its current
            // velocity suggests. Keep away from the anchor as well as the tip.
            float extra=fixed?15.f:(u.type==216?29.f:23.f);
            float margin=fixed?0.f:(u.type==216 && u.variant==0?151.f:102.f);
            dangers.push_back({u.pos,fixed?Vec{}:u.vel*.43f,{},u.radius+extra,0,100,false,margin});
        }
        focus=target.type;
    }
    static Body advance(Body p,Vec a){
        p.pos=p.pos+p.vel;
        float push=a.x*a.y!=0?.37335f:.528f;
        p.vel.x=p.vel.x*(a.y && !a.x?.788f:.88f)+a.x*push;
        p.vel.y=p.vel.y*(a.x && !a.y?.788f:.88f)+a.y*push;
        auto wall=[](float& x,float& speed,float lo,float hi){
            if(x<lo){x=lo;speed=max(0.f,speed);}
            if(x>hi){x=hi;speed=min(0.f,speed);}
        };
        wall(p.pos.x,p.vel.x,70,570);wall(p.pos.y,p.vel.y,top,bottom);
        return p;
    }
    float risk(Vec pos,int t)const{
        float sum=0;
        for(auto& a:dangers){
            if(t<a.start||t>a.end)continue;
            Vec q=pos-(a.pos+a.vel*float(t));
            if(a.beam)q=q-a.ray*max(0.f,q.dot(a.ray));
            float d2=q.len2();
            if(d2>=sq(a.radius+14))continue;
            float gap=std::sqrt(d2)-a.radius;
            sum+=sq(14-gap)*.028f;
            if(gap<3)sum+=sq(3-gap)*2;
            if(gap<0)sum+=1000-70*gap;
        }
        return sum*max(.28f,1.f-.024f*t);
    }
    static float miss(Body p,Vec d,int fire,Vec drift={}){
        Vec dir=dirs[fire];
        float along=d.dot(dir);
        if(along<=0)return 999;
        Vec extra=p.vel*1.2f;
        extra=extra-dir*min(0.f,extra.dot(dir));
        Vec v=dir*10+extra-drift;
        float flight=along/max(3.f,v.dot(dir));
        return (d-v*flight).length()+max(0.f,flight-27)*6;
    }
    virtual float position(Body b,int t,int frame)const{
        Vec p=b.pos;
        float edge=min(min(p.x-70,570-p.x),min(p.y-top,bottom-p.y));
        float penalty=.004f*sq(max(0.f,28-edge));
        if(barrage){
            float distance=(p-Vec{320,280}).length();
            penalty+=.0042f*sq(max(0.f,176-distance));
            penalty+=.085f*max(0.f,176-flank*(p.x-320));
            penalty+=.006f*sq(max(0.f,33-edge));
        }
        if(adds){
            float x=min(p.x-70,570-p.x),y=min(p.y-top,bottom-p.y);
            penalty+=.0022f*sq(max(0.f,113-x-y))+.0017f*sq(max(0.f,46-edge));
            for(auto &a:dangers){
                if(!a.margin)continue;
                float dist=(p-(a.pos+a.vel*t)).length();
                penalty+=.0024f*sq(max(0.f,a.margin-dist));
            }
        }
        if(!target.type)return penalty+std::abs(p.x-(320+flank*191))*.045f+std::abs(p.y-(top+bottom)*.5f)*.046f;
        bool heart=target.type==78;
        Vec drift=heart||target.type==60?Vec{}:target.vel*.58f;
        Vec d=target.pos+drift*(t*.5f)-p;
        float distance=d.length();
        float offset=min(std::abs(d.x),std::abs(d.y));
        int fire=std::abs(d.x)>std::abs(d.y)?(d.x<0?1:2):(d.y<0?3:4);
        float missBy=miss(b,d,fire,drift);
        float r=target.radius;
        float ideal=heart?197.f:(target.type==60?89.f:target.type==216?186.f:target.type==247?172.f:143.f);
        float alignment=.042f*offset+.074f*max(0.f,offset-r*.52f);
        float gap=std::abs(distance-ideal);
        float spacing=.034f*gap+.049f*max(0.f,distance-224);
        int until=(frame+t-shot)%22;
        bool ready=until<=1 || until>=21;
        float aim=min(135.f,missBy)*.009f+max(0.f,min(90.f,missBy-r))*(ready?.29f:.012f);
        return penalty+spacing+alignment+aim+.032f*b.vel.len2();
    }
    // Re-plan the three successive movement intervals each display frame.
    // No game state is changed by a rollout.
    void search(Body b,int frame,int depth,int first,float cost){
        static constexpr int split[]={0,6,14,24};
        for(int m=0;m<9;m++){
            int initial=depth?first:m;
            float c=cost+(!depth && m!=lastMove?.12f:0);
            Body future=b;
            for(int t=split[depth]+2;t<=split[depth+1];t+=2){
                future=advance(advance(future,dirs[m]),dirs[m]);
                c+=risk(future.pos,t);
                if(c>=best)break;
                c+=position(future,t,frame)*.25f;
            }
            if(c>=best)continue;
            if(depth<2)search(future,frame,depth+1,initial,c);
            else{best=c;chosen=initial;}
        }
    }
    virtual ~Pilot()=default;
    Keys decide(const View& v){
        sense(v);
        best=1e20f;chosen=0;
        search(v.player,v.frame,0,0,0);
        lastMove=chosen;
        return {chosen,aim(v)};
    }
    virtual int aim(const View& v)const{
        float least=1e9;
        int fire=0;
        for(auto& u:v.entities){
            if(u.type<10 || u.type>=1000 || !targetable(u) || u.coll<2 || (u.type==78&&u.variant!=0))continue;
            auto drift=u.type==60||u.type==78?Vec{}:u.vel*.65f;
            Vec d=u.pos-v.player.pos;
            for(int i=1;i<=4;i++){
                float err=miss(v.player,d,i,drift);
                float cost=std::abs(err)*.18f+max(0.f,err-u.radius-3)*4+d.length()*.012f;
                if(u.type==60)cost-=12;
                if(barrage && u.type==78)cost-=15;
                if(u.type==focus)cost-=6;
                if(cost<least){least=cost;fire=i;}
            }
        }
        return fire;
    }
};
}
