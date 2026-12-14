#pragma once
#include "pilot.hpp"
#include <cstdio>

namespace heart {
struct LambFight {
    int phase=0, state=-1;
    float initial=0,head=0,body=0;
    bool split=false;
    void observe(const View& v,FILE* log){
        head=body=0;state=-1;
        for(const auto& u:v.entities){
            if(u.type!=273)continue;
            if(u.variant==0){
                state=u.state*10+u.coll;
                head=max(0.f,u.hp);
                if(v.frame==0)initial=head;
            }else if(u.hp>0){
                body+=u.hp;
                split=true;
            }
        }
        int prior=phase;
        if(split && head && body)phase=1;
        else if(split && (head || body))phase=2;
        if(prior!=phase)
            fprintf(log,"SPLIT phase=%d frame=%d head=%.1f body=%.1f\n",phase,v.frame,head,body);
    }
};

struct LambPilot : Pilot {
    Unit head{},body{};
    int blastUntil=-1;
    bool divided=false,spiral=false;
    float wave=0;
    // Five arms are 72 degrees apart. Each successive group advances
    // 4.5 degrees in six frames while individual tears travel straight.
    void updateWave(const View& v){
        spiral=false;
        if(!head.type || head.state!=10)return;
        float closest=120;
        for(auto& u:v.entities){
            if(u.type!=9 || std::abs(u.vel.length()-12)>.02f)continue;
            float dist=(u.pos-head.pos).length();
            if(dist>=closest)continue;
            closest=dist;
            wave=std::atan2(u.vel.y,u.vel.x)/rad+dist*.125f;
            spiral=true;
        }
    }
    float waveCost(Body p,Vec relative,int t,float edge)const{
        float r=relative.length();
        float angle=std::atan2(relative.y,relative.x)/rad;
        float gap=std::abs(std::remainder(angle-wave-.75f*t+.125f*r-36.f,72.f));
        return .11f*gap+.025f*sq(max(0.f,gap-17))+.0028f*sq(r-119)
              +.009f*sq(max(0.f,91-r))+.006f*sq(max(0.f,26-edge))+.012f*p.vel.len2();
    }
    // Model the small curving tears separately from fixed-speed rings.
    // Split a predicted arc into three short chords. Refit next frame.
    void predictHoming(Body player){
        int count=int(dangers.size());
        for(int i=0;i<count;i++){
            auto a=dangers[i];
            if(a.beam || a.margin || a.radius>22)continue;
            Vec vel=a.vel*2;
            float speed=vel.length();
            if(speed>11.96f || std::abs(speed-9)<.02f || std::abs(speed-8)<.02f ||
               std::abs(speed-7)<.02f || (a.pos-player.pos).length()>215)continue;
            Vec q=a.pos;
            for(int j=0;j<3;j++){
                Vec first=q;
                for(int k=1;k<=4;k++){
                    q=q+vel;
                    Vec delta=player.pos+player.vel*(1.5f*(4*j+k))-q;
                    float d=delta.length();
                    if(d<100)vel=vel*.98f+delta*(.40f/max(.01f,d));
                }
                Vec drift=(q-first)*.125f;
                Threat arc{first-drift*(8*j),drift,{},a.radius+1.5f*j,8*j+2,8*j+8};
                if(!j)dangers[i]=arc;
                else dangers.push_back(arc);
            }
        }
    }
    int start=0,oldState=-1,orbit=0;
    // The cross is centred above the head. Its windup lasts about one
    // second. Once the rays appear, unwrap their angles modulo 90 degrees.
    bool cross=false,lit=false;
    int sx=1,sy=1;
    Vec origin{};
    float rotation=0;
    std::array<Vec,25> ray{};
    void scanCross(const View& v){
        const Unit* beam=nullptr;
        for(auto& u:v.entities)if(u.type==7 && u.variant==1){beam=&u;break;}
        bool wasCross=cross;
        cross=beam || (head.type && head.state==11);
        if(!cross){rotation=0;lit=false;return;}
        origin=beam?beam->pos:head.pos+Vec{0,-30};
        if(!wasCross || (!beam && v.frame-start<4)){
            Vec d=v.player.pos-origin;
            auto side=[](float loc,float diff,float lo,float hi){
                if(loc-lo<75 && diff>-34)return 1;
                if(hi-loc<75 && diff<34)return -1;
                if(std::abs(diff)<35)return loc<(lo+hi)*.5f?1:-1;
                return diff>0?1:-1;
            };
            sx=side(origin.x,d.x,70,570);sy=side(origin.y,d.y,150,410);
            if(origin.y<244 && d.y>-67)sy=1;
            if(origin.y>316 && d.y<67)sy=-1;
        }
        if(beam){
            rotation+=std::remainder(beam->angle-rotation,90.f);
            rotation=std::clamp(rotation,-90.f,90.f);
        }
        lit=beam;
        for(int t=2;t<=24;t+=2){
            float angle=rotation;
            if(std::abs(angle)>.2f)angle=std::copysign(min(90.f,std::abs(angle)+t),angle);
            ray[t]={std::cos(angle*rad),std::sin(angle*rad)};
        }
        dangers.erase(std::remove_if(dangers.begin(),dangers.end(),
                         [](const Threat& a){return a.beam;}),dangers.end());
    }
    float crossCost(Body p,int t,int frame)const{
        Vec d=p.pos-origin;
        float x=d.dot(ray[t]),y=d.y*ray[t].x-d.x*ray[t].y;
        float space=min(std::abs(x),std::abs(y));
        float clearance=0;
        if(lit || frame+t-start>=54)
            clearance=.26f*sq(max(0.f,58-space))+12.f*sq(max(0.f,36-space))+(space<26?4000:0);
        float lane=lit?std::abs(std::abs(x)-94)+std::abs(std::abs(y)-94)
                      :std::abs(x-sx*94)+std::abs(y-sy*94);
        return clearance+.237f*lane+.022f*p.vel.len2();
    }
    void sense(const View& v)override{
        Pilot::sense(v);
        head=body={};
        for(auto& a:dangers)if(a.radius<=22)a.radius+=2;
        for(const auto& u:v.entities)if(u.type==273 && u.hp>0){
            if(!u.variant)head=u;
            else body=u;
        }
        if(oldState!=head.state){start=v.frame;oldState=head.state;}
        if(body.type || head.state==15)divided=true;
        scanCross(v);
        updateWave(v);
        // The explosive volley flies straight at speed 7. Its impacts
        // are individually timed, so keep clear of the entire landing path.
        if(head.type && head.state==8 && !divided)blastUntil=v.frame+50;
        if(v.frame<=blastUntil){
            for(auto& a:dangers){
                if(!a.beam && !a.margin && std::abs(a.vel.length()-3.5f)<.03f)
                    a.radius=86;
            }
        }
        predictHoming(v.player);
        if(target.type!=18 || (target.pos-v.player.pos).length()>125){
            if(body.type && body.coll>=2)target=body;
            else if(head.type && head.coll>=2)target=head;
        }
        focus=target.type;
        Vec d=v.player.pos-head.pos;
        if(!head.type || d.length()>210 || std::abs(v.player.pos.x-320)<82)orbit=0;
        if(!orbit && head.type && d.length()<172 && (v.player.pos.x-320)*d.x>0 &&
            std::abs(v.player.pos.x-320)>145)orbit=head.pos.y>280?-1:1;
    }
    float position(Body p,int t,int frame)const override{
        float c=Pilot::position(p,t,frame);
        if(cross)return .13f*c+crossCost(p,t,frame);
        if(!head.type)return c;
        Vec d=p.pos-(head.pos+head.vel*(t*.44f));
        float edgeX=min(p.pos.x-70,570-p.pos.x),edgeY=min(p.pos.y-150,410-p.pos.y);
        c+=.004f*sq(max(0.f,110-edgeX-edgeY))+.003f*sq(max(0.f,45-min(edgeX,edgeY)));
        if(spiral)return waveCost(p,d,t,min(edgeX,edgeY))+.055f*c;
        if(head.state==10)c+=.014f*sq(max(0.f,49-min(edgeX,edgeY)));
        if(divided)c+=.006f*sq(max(0.f,157-edgeX-edgeY));
        if(head.state==8 && !divided){
            // There is no aim penalty on the far side of the room until
            // the projectiles are past us. Maximise separation on windup.
            float reach=max(0.f,305-d.length());
            float penalty=c*.15f+.20f*reach+.002f*sq(reach);
            // At a corner, begin the sidestep before an explosive projectile
            // reaches the normal search horizon.
            for(auto& a:dangers)if(a.radius==86){
                Vec delta=p.pos-(a.pos+a.vel*t);
                float along=std::clamp(delta.dot(a.vel)/max(1.f,a.vel.len2()),0.f,34.f);
                penalty+=.018f*sq(max(0.f,104-(delta-a.vel*along).length()));
            }
            return penalty;
        }
        if(orbit){
            float sign=head.pos.x>320?-1:1;
            return .45f*c+.21f*max(0.f,132-d.y*orbit)+.32f*max(0.f,166-d.x*sign)
                +.009f*sq(max(0.f,142-d.length()));
        }
        return c+.008f*sq(max(0.f,212-d.length()));
    }
};
}
