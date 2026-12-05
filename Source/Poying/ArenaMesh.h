#pragma once
#include "Training.h"
#include <vector>

namespace camp {
struct Point {
    float x,y,z;
    Point operator+(Point b)const{return{x+b.x,y+b.y,z+b.z};}
    Point operator-(Point b)const{return{x-b.x,y-b.y,z-b.z};}
    Point operator*(float k)const{return{x*k,y*k,z*k};}
};
inline Point cross(Point a,Point b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Point unit(Point p){float d=std::sqrt(p.x*p.x+p.y*p.y+p.z*p.z);return p*(1/std::max(.0001f,d));}
struct Color {float r,g,b;};
inline Color color(int rgb){return{((rgb>>16)&255)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f};}
struct Vertex {Point p,n;Color c;};
struct Mesh {
    std::vector<Vertex> vertices;
    void tri(Point a,Point b,Point c,int tint){
        Point n=unit(cross(b-a,c-a)); Color k=color(tint);
        float l=.73f+.27f*std::abs(n.x*.4f-n.y*.42f+n.z*.81f);
        Color lit{k.r*l,k.g*l,k.b*l};
        vertices.insert(vertices.end(),{{a,n,lit},{b,n,lit},{c,n,lit}});
    }
    void quad(Point a,Point b,Point c,Point d,int tint){tri(a,b,c,tint);tri(a,c,d,tint);}
    void pillar(Point a,Point b,float r,float end,int sides,int tint){
        Point axis=unit(b-a);
        Point u=unit(cross(axis,std::abs(axis.z)>.90f?Point{1,0,0}:Point{0,0,1}));
        Point v=cross(axis,u);
        for(int i=0;i<sides;i++){
            float t=2*pi*i/sides, q=2*pi*(i+1)/sides;
            Point d=u*std::cos(t)+v*std::sin(t),e=u*std::cos(q)+v*std::sin(q);
            quad(a+d*r,a+e*r,b+e*end,b+d*end,tint);
            tri(b,b+d*end,b+e*end,tint);tri(a,a+e*r,a+d*r,tint);
        }
    }
    void box(Point p,float x,float y,float z,int tint){
        Point a{p.x-x,p.y-y,p.z},b{p.x+x,p.y-y,p.z},c{p.x+x,p.y+y,p.z},d{p.x-x,p.y+y,p.z};
        Point h{0,0,z};quad(a,b,b+h,a+h,tint);quad(b,c,c+h,b+h,tint);
        quad(c,d,d+h,c+h,tint);quad(d,a,a+h,d+h,tint);quad(a+h,b+h,c+h,d+h,tint);
    }
};
inline void banner(Mesh &m,float x,float y,float h,int tint){
    m.pillar({x,y,0},{x,y,h+.3f},.07f,.05f,7,0x593f32);
    m.pillar({x-.60f,y,h},{x+.60f,y,h},.05f,.05f,6,0xc79658);
    auto cloth=[&](float w,float top,float bottom,int c,float off){
        Point a{x-w,y-off,top},b{x+w,y-off,top},d{x-w,y-.16f-off,bottom},e{x+w,y-.16f-off,bottom};
        m.quad(a,b,e,d,c);m.tri(d,e,{x,y-.19f-off,bottom-.45f},c);
    };
    cloth(.52f,h,h-2,0xe2ad68,0);cloth(.46f,h-.04f,h-1.90f,tint,.015f);
    float z=h-.93f;
    m.quad({x,y-.14f,z+.39f},{x+.23f,y-.14f,z},{x,y-.14f,z-.39f},{x-.23f,y-.14f,z},0xe9c381);
}
inline void landscape(Mesh &m){
    m.box({0,0,-.25f},90,90,.25f,0xb7986e);
    for(int i=0;i<24;i++){
        float x=(i-11.5f)*4.4f,y=58+(i%4)*2.5f,h=5+(i*13%10);
        m.pillar({x,y,-1},{x+1.4f,y,h},7.2f,.25f,5,i%2?0x84897c:0x939681);
    }
    // Central packed-earth battle road from outer approach to inner command tent
    m.box({0,18.5f,.006f},2.35f,24.5f,.008f,0xa7885f);
    for(int i=0;i<420;i++){
        float x=((i*97)%640)/16.f-20,y=((i*197)%920)/18.f-8;
        m.tri({x,y,.011f},{x+.04f,y+.07f,.011f},{x+.22f,y+.04f,.011f},i%3?0xaf9068:0xc5ab82);
    }
    auto gateWall=[&](float wy,int span,int gap){
        for(int i=-span;i<=span;i++){
            if(std::abs(i)<gap)continue;
            float x=i*.53f,h=2.35f+(i*i%5)*.08f;
            m.pillar({x,wy,0},{x,wy,h},.26f,.25f,6,i%2?0x76604a:0x80694e);
            m.pillar({x,wy,h},{x,wy,h+.45f},.25f,.01f,6,0xa68b64);
        }
        for(float x:{-2.45f,2.45f})m.box({x,wy,0},.24f,.29f,4.65f,0x673e31);
        m.box({0,wy,3.95f},3.28f,.46f,.42f,0x763e2d);
        m.box({0,wy,4.37f},3.55f,.60f,.19f,0x464b43);
    };
    gateWall(9.f,20,5);
    gateWall(25.f,22,5);
    // Side palisades enclosing Courtyard 2 and Courtyard 3, plus northern wall
    for(int i=18;i<=84;i++){
        float y=i*.52f;
        for(float sx:{-11.6f,11.6f}){
            float h=2.4f+(i%4)*.09f;
            m.pillar({sx,y,0},{sx,y,h},.25f,.24f,6,i%2?0x755f49:0x816a4f);
            m.pillar({sx,y,h},{sx,y,h+.42f},.24f,.01f,6,0xa48962);
        }
    }
    for(int i=-22;i<=22;i++){
        float x=i*.52f,h=2.55f+(i*i%4)*.08f;
        m.pillar({x,46.2f,0},{x,46.2f,h},.26f,.25f,6,0x735d47);
    }
    auto tent=[&](float x,float y,float sx,float sy,float h,int roofA,int roofB){
        Point a{x-sx,y-sy,0},b{x+sx,y-sy,0},c{x+sx,y+sy,0},d{x-sx,y+sy,0};
        Point e{x,y-sy,h},f{x,y+sy,h};
        m.quad(a,e,f,d,roofA);m.quad(e,b,c,f,roofB);m.tri(a,b,e,0x675849);m.tri(d,f,c,0x675849);
        m.tri(a,{x-.26f,y-sy-.01f,0},e,roofB);m.tri({x+.26f,y-sy-.01f,0},b,e,0xc0a27b);
    };
    for(float x:{-10.2f,10.2f})for(float y:{-1.8f,4.2f})tent(x,y,1.7f,1.6f,2.55f,0xb79c76,0xd0b88f);
    for(float x:{-9.6f,9.6f})for(float y:{14.2f,20.2f})tent(x,y,1.5f,1.8f,2.65f,0xad8f69,0xc8ae84);
    // Courtyard 2 central banner plinth
    m.pillar({0,19.2f,0},{0,19.2f,.36f},.88f,.78f,8,0x7c7265);
    m.pillar({0,19.2f,.36f},{0,19.2f,.52f},.68f,.62f,8,0x9b896c);
    // Courtyard 3 main command pavilion (中军帅帐) and war braziers
    m.box({0,43.8f,0},4.8f,2.1f,2.65f,0x6d362c);
    tent(0,43.8f,5.3f,2.4f,4.55f,0x494d46,0x5a5e55);
    m.box({0,41.65f,2.45f},2.4f,.22f,.38f,0xc79a52);
    for(float x:{-6.8f,6.8f})for(float y:{30.f,37.2f}){
        m.pillar({x,y,0},{x,y,.85f},.32f,.42f,6,0x4c4640);
        m.pillar({x,y,.85f},{x,y,1.18f},.35f,.06f,6,0xe88735);
    }
    for(float x:{-6.f,6.f}){
        banner(m,x,5.5f,4.6f,0x973d30);banner(m,x,-3.2f,3.7f,0x294f52);
        banner(m,x,23.2f,4.7f,0x973d30);banner(m,x,28.2f,4.9f,0x852d26);
        banner(m,x*.85f,41.2f,5.3f,0x6e2420);
    }
    for(float x:{-8.5f,8.5f}){
        m.box({x,1,0},.65f,.57f,.88f,0x815738);
        m.box({x,1,.71f},.67f,.59f,.09f,0x4f4d44);
    }
}
inline void woodenGate(Mesh &m,float wy,float openAnim){
    for(float side:{-1.f,1.f}){
        float hingeX=side*2.22f, ang=side*openAnim*1.36f;
        Vec dir{-side*std::cos(ang), std::sin(ang)};
        Point a{hingeX,wy-.08f,.05f}, b{hingeX+dir.x*2.18f,wy-.08f+dir.y*2.18f,.05f};
        Point c{b.x,b.y,3.78f}, d{a.x,a.y,3.78f};
        m.quad(a,b,c,d,0x6b4733);m.quad(b,a,d,c,0x5c3c2b);
        for(float z:{.85f,1.95f,3.05f}){
            Point s0{hingeX,wy-.11f,z}, s1{hingeX+dir.x*2.15f,wy-.11f+dir.y*2.15f,z};
            m.pillar(s0,s1,.055f,.055f,4,0x3d3b37);
        }
    }
}
inline void fighter(Mesh &m,Vec pos,float yaw,float altitude,float fallen,float blade,bool hero,HeroStyle style,UnitKind kind,bool shield,bool guardBroken,int flash,float gait,float t,bool warning,float reach,bool musouGlow=false){
    float scale=hero?1.03f:kind==UnitKind::General?1.28f:kind==UnitKind::Captain?1.11f:kind==UnitKind::Archer?.96f:1.f;
    float sn=std::sin(yaw),cs=std::cos(yaw),lean=fallen*1.43f;
    auto p=[&](float x,float y,float z){
        x*=scale; y*=scale; z*=scale;
        float k=y*std::cos(lean)+z*std::sin(lean),h=z*std::cos(lean)-y*std::sin(lean);
        return Point{pos.x+x*cs+k*sn,pos.y-x*sn+k*cs,altitude+h};
    };
    bool twin = hero && style==HeroStyle::TwinHalberd;
    int cloth=hero?(twin?0x8c2924:0x196467):kind==UnitKind::General?0x7d2320:kind==UnitKind::Captain?0xa93329:kind==UnitKind::Archer?0x685738:shield?0x77372f:0x993e30;
    int armor=hero?(musouGlow?0x5c6848:(twin?0x382d30:0x334c4c)):kind==UnitKind::General?0x2d282b:kind==UnitKind::Captain?0x493b34:kind==UnitKind::Archer?0x484339:0x534b48;
    int trim=hero?(musouGlow?0xffdf7a:(twin?0xe39b4b:0xbb9258)):kind==UnitKind::General?0xe0ae4f:kind==UnitKind::Captain?0xd6a449:0x9e7d4f;
    if(flash){armor=flash==2?0xffdd8e:0xffded0;cloth=armor;}
    float walk=.15f*std::sin(t*12)*gait;
    for(float side:{-1.f,1.f}){
        Point foot=p(side*.18f,walk*side,.09f),knee=p(side*.17f,.03f,.50f);
        m.pillar(foot,knee,.10f*scale,.115f*scale,6,0x39332f);
        m.pillar(knee,p(side*.13f,0,.91f),.14f*scale,.15f*scale,6,cloth);
    }
    m.pillar(p(0,0,.62f),p(0,0,1.12f),.39f*scale,.24f*scale,8,cloth);
    m.pillar(p(0,0,.89f),p(0,0,1.42f),.24f*scale,.36f*scale,8,armor);
    m.pillar(p(0,0,.97f),p(0,0,1.04f),.29f*scale,.29f*scale,8,trim);
    m.pillar(p(0,0,1.45f),p(0,.018f,1.82f),.19f*scale,.21f*scale,8,0xca986c);
    m.pillar(p(0,0,1.72f),p(0,0,1.99f),.26f*scale,.12f*scale,8,armor);
    if(hero){
        m.pillar(p(0,0,1.97f),p(0,-.19f,2.34f),.10f,.085f,5,musouGlow?0xffd35b:(twin?0xe68435:0xb44636));
        int capeA=twin?0x9e2f28:0x207575, capeB=twin?0x75211c:0x185955;
        m.tri(p(-.32f,-.16f,1.4f),p(.32f,-.16f,1.4f),p(.24f,-.48f,.41f),capeA);
        m.tri(p(-.32f,-.16f,1.4f),p(.24f,-.48f,.41f),p(-.31f,-.42f,.52f),capeB);
    } else if(kind==UnitKind::Captain){
        m.pillar(p(0,-.14f,1.35f),p(0,-.26f,2.48f),.04f,.03f,5,0x63452f);
        m.quad(p(0,-.24f,2.44f),p(0,-.62f,2.34f),p(0,-.56f,1.82f),p(0,-.20f,1.92f),0xd99b38);
    } else if(kind==UnitKind::General){
        for(float side:{-1.f,1.f})
            m.pillar(p(side*.07f,0,1.96f),p(side*.34f,-.34f,2.52f),.075f,.03f,5,0xc93528);
        m.tri(p(-.38f,-.16f,1.42f),p(.38f,-.16f,1.42f),p(.32f,-.55f,.34f),0x7d2320);
        m.tri(p(-.38f,-.16f,1.42f),p(.32f,-.55f,.34f),p(-.34f,-.52f,.38f),0x5e1918);
    }

    if(kind==UnitKind::Archer){
        for(float side:{-1.f,1.f}){
            Point hand=p(side*.22f,.38f,1.22f);
            m.pillar(p(side*.30f,0,1.34f),hand,.11f,.075f,6,cloth);
        }
        m.pillar(p(-.05f,.48f,.78f),p(-.02f,.56f,1.25f),.038f,.035f,5,0x6e4a2e);
        m.pillar(p(-.02f,.56f,1.25f),p(-.05f,.48f,1.72f),.035f,.038f,5,0x6e4a2e);
        Point pull = warning ? p(.04f,.18f,1.25f) : p(-.04f,.47f,1.25f);
        m.pillar(p(-.05f,.48f,.78f),pull,.014f,.014f,4,0xdcd4be);
        m.pillar(p(-.05f,.48f,1.72f),pull,.014f,.014f,4,0xdcd4be);
        if(warning) m.pillar(pull,p(0,.88f,1.25f),.022f,.025f,4,0xe8d9a8);
    } else if(twin){
        float s=std::sin(blade),c=std::cos(blade);
        for(float side:{-1.f,1.f}){
            float sb=side>0?s:-s*.85f, cb=c;
            auto hw=[&](float d,float z){return p(side*.30f+d*sb,.18f+d*cb,z);};
            m.pillar(p(side*.32f,0,1.35f),hw(.10f,1.08f),.125f*scale,.08f*scale,7,cloth);
            m.pillar(p(side*.31f,0,1.33f),p(side*.32f,0,1.46f),.19f*scale,.13f*scale,7,trim);
            m.pillar(hw(-.38f,.92f),hw(1.38f,1.26f),.040f,.042f,6,0x593a28);
            m.quad(hw(1.10f,1.22f),hw(1.22f,1.52f),hw(1.62f,1.56f),hw(1.48f,1.24f),musouGlow?0xfff2ba:0xeae2ca);
            m.tri(hw(1.16f,1.22f),hw(1.36f,1.02f),hw(1.44f,1.23f),0xd8a34e);
        }
    } else {
        float s=std::sin(blade),c=std::cos(blade);
        auto weapon=[&](float d,float z){return p(.12f+d*s,.15f+d*c,z);};
        for(float side:{-1.f,1.f}){
            Point hand=weapon(side*.25f,1.02f+side*.06f);
            m.pillar(p(side*.32f,0,1.35f),hand,.125f*scale,.08f*scale,7,cloth);
            m.pillar(p(side*.31f,0,1.33f),p(side*.32f,0,1.46f),.19f*scale,.13f*scale,7,kind==UnitKind::General?trim:armor);
        }
        float wReach=reach/scale;
        m.pillar(weapon(-.72f,.89f),weapon(wReach-.50f,1.27f),.045f*scale,.046f*scale,6,0x64452e);
        m.pillar(weapon(wReach-.60f,1.26f),weapon(wReach-.48f,1.28f),.09f*scale,.08f*scale,6,0xd6aa60);
        m.quad(weapon(wReach-.51f,1.24f),weapon(wReach-.48f,1.48f),weapon(wReach+.14f,1.62f),weapon(wReach-.05f,1.32f),musouGlow?0xfff1b8:0xe7e0c6);
    }
    if(shield){
        float sx = guardBroken ? -.62f : -.18f;
        float sy = guardBroken ? -.05f : .36f;
        m.pillar(p(sx,sy,1.01f),p(sx,sy+.12f,1.01f),.49f,.46f,8,guardBroken?0xd49b57:0xb58f54);
        m.pillar(p(sx,sy+.12f,1.01f),p(sx,sy+.17f,1.01f),.39f,.38f,8,0x4b5752);
    }
    if(warning)m.pillar(p(0,0,2.24f),p(0,0,2.60f),.14f*scale,.01f,4,kind==UnitKind::General?0xff5533:0xffad37);
}
inline void groundArc(Mesh &m,Vec center,float yaw,float a0,float a1,float rInner,float rOuter,int segs,int tint,float z=.032f){
    for(int i=0;i<segs;i++){
        float t0=a0+(a1-a0)*i/float(segs), t1=a0+(a1-a0)*(i+1)/float(segs);
        Vec d0=forward(yaw+t0), d1=forward(yaw+t1);
        m.quad({center.x+d0.x*rInner,center.y+d0.y*rInner,z},
               {center.x+d0.x*rOuter,center.y+d0.y*rOuter,z},
               {center.x+d1.x*rOuter,center.y+d1.y*rOuter,z},
               {center.x+d1.x*rInner,center.y+d1.y*rInner,z},tint);
    }
}
inline void groundLane(Mesh &m,Vec start,float yaw,float halfW,float len,int tint,float z=.030f){
    Vec f=forward(yaw), r{f.y,-f.x};
    Vec a=start-r*halfW, b=start+r*halfW, c=b+f*len, d=a+f*len;
    m.quad({a.x,a.y,z},{b.x,b.y,z},{c.x,c.y,z},{d.x,d.y,z},tint);
}
inline void dynamicMesh(Mesh &m,const Training &g,bool showDebug=false){
    m.vertices.clear();
    woodenGate(m,9.f,g.gate1Anim);
    woodenGate(m,25.f,g.gate2Anim);
    banner(m,0.f,19.2f,5.6f,g.bannerCaptured?0x1f7572:0xa12d25);

    auto shadow=[&](Vec p,float r){m.pillar({p.x,p.y,.015f},{p.x,p.y,.021f},r,r,12,0x968263);};
    shadow(g.pos,.54f);
    if(g.perfectTimer>0)
        groundArc(m,g.pos,-g.time*4.5f,-pi,pi,.58f,.78f,16,0x7ef2e6,.030f);
    else if(g.musou>=Training::maxMusou || g.move==Move::Musou)
        groundArc(m,g.pos,g.time*2.2f,-pi,pi,.56f,.72f,16,0xf7ca59,.026f);

    if(const Soldier* locked = g.getLockedEnemy()){
        float lr = locked->kind==UnitKind::General ? .96f : .72f;
        groundArc(m,locked->pos,g.time*3.2f,-pi,pi,lr,lr+.16f,16,0xffd75e,.036f);
        groundArc(m,locked->pos,-g.time*3.2f,-.35f,.35f,lr+.22f,lr+.36f,4,0xff6e42,.038f);
        groundArc(m,locked->pos,-g.time*3.2f,pi-.35f,pi+.35f,lr+.22f,lr+.36f,4,0xff6e42,.038f);
    }

    // Destructible battlefield props (Explosive Oil Jars & Supply Crates)
    for(const auto &pr:g.props){
        if(!pr.intact || (g.mode==GameMode::Campaign && pr.stageTag>g.stage+1)) continue;
        shadow(pr.pos,.46f);
        if(pr.kind==PropKind::OilJar){
            m.pillar({pr.pos.x,pr.pos.y,0.f},{pr.pos.x,pr.pos.y,.48f},.34f,.42f,8,0xa83226);
            m.pillar({pr.pos.x,pr.pos.y,.48f},{pr.pos.x,pr.pos.y,.88f},.42f,.27f,8,0xc43b2b);
            m.pillar({pr.pos.x,pr.pos.y,.52f},{pr.pos.x,pr.pos.y,.60f},.43f,.43f,8,0xf0a648);
            m.pillar({pr.pos.x,pr.pos.y,.88f},{pr.pos.x,pr.pos.y,.98f},.30f,.28f,8,0x594230);
        } else {
            m.box({pr.pos.x,pr.pos.y,0.f},.44f,.44f,.74f,0x8c633e);
            m.box({pr.pos.x,pr.pos.y,.66f},.46f,.46f,.10f,0x614830);
            m.box({pr.pos.x,pr.pos.y,.34f},.14f,.47f,.16f,pr.dropsWine?0xdba349:0x76ad78);
        }
    }

    // Collectible pickups (Meat Bun & War Wine)
    for(const auto &pk:g.pickups){
        if(!pk.active) continue;
        float bob = .12f + .06f*std::sin(g.time*5.5f);
        groundArc(m,pk.pos,g.time*2.f,-pi,pi,.36f,.48f,12,pk.kind==PickupKind::MeatBun?0x72db8e:0xf5ba4c,.026f);
        if(pk.kind==PickupKind::MeatBun){
            m.pillar({pk.pos.x,pk.pos.y,.18f+bob},{pk.pos.x,pk.pos.y,.42f+bob},.28f,.18f,8,0xf5ebd6);
            m.pillar({pk.pos.x,pk.pos.y,.42f+bob},{pk.pos.x,pk.pos.y,.48f+bob},.18f,.04f,8,0xe6d4b3);
        } else {
            m.pillar({pk.pos.x,pk.pos.y,.15f+bob},{pk.pos.x,pk.pos.y,.52f+bob},.24f,.15f,8,0xa63329);
            m.pillar({pk.pos.x,pk.pos.y,.52f+bob},{pk.pos.x,pk.pos.y,.64f+bob},.17f,.14f,8,0xe8b24c);
        }
    }

    for(const auto &s:g.soldiers){
        if(g.mode==GameMode::Campaign && s.stageTag>g.stage+1) continue;
        float shadowR = s.kind==UnitKind::General ? .62f : (s.kind==UnitKind::Captain ? .50f : .43f);
        shadow(s.pos,shadowR);

        if(s.hp>0 && s.kind==UnitKind::General){
            if(s.hp <= s.maxHp * 3 / 5)
                groundArc(m,s.pos,-g.time*2.6f,-pi,pi,.62f,.76f,14,0xd9442b,.024f);
            if(s.warning>0){
                if(s.bossMove==BossAttack::Slam){
                    float fill=clamp(1.f-s.warning/.78f,.12f,1.f);
                    groundArc(m,s.pos,s.yaw,-.70f,.70f,.5f,3.45f,12,0xa83828,.026f);
                    groundArc(m,s.pos,s.yaw,-.70f,.70f,.5f,.5f+2.95f*fill,12,0xff6b3d,.032f);
                } else if(s.bossMove==BossAttack::Sweep){
                    float fill=clamp(1.f-s.warning/.86f,.12f,1.f);
                    groundArc(m,s.pos,s.yaw,-2.25f,2.25f,.6f,3.58f,20,0xa83828,.026f);
                    groundArc(m,s.pos,s.yaw,-2.25f,2.25f,.6f,.6f+2.98f*fill,20,0xff6b3d,.032f);
                } else if(s.bossMove==BossAttack::Charge){
                    float fill=clamp(1.f-s.warning/.86f,.10f,1.f);
                    groundLane(m,s.pos,s.yaw,.82f,5.6f,0x993124,.026f);
                    groundLane(m,s.pos,s.yaw,.76f,5.6f*fill,0xff743d,.032f);
                }
            } else if(s.vulnerable>0){
                groundArc(m,s.pos,g.time*3.f,-pi,pi,.68f,.84f,14,0xffd269,.028f);
            }
        } else if(s.hp>0 && s.kind==UnitKind::Archer && s.warning>0){
            groundLane(m,s.pos,s.yaw,.06f,8.8f,s.warning<.36f?0xff5c3b:0xc76b3c,.028f);
        }

        float attackPose=.48f;
        if(s.warning>0){
            if(s.kind==UnitKind::General && s.bossMove==BossAttack::Slam)
                attackPose=-.12f - 1.15f*clamp(1.f-s.warning/.78f,0.f,1.f);
            else if(s.kind==UnitKind::General && s.bossMove==BossAttack::Sweep)
                attackPose=-2.1f + 3.8f*clamp((.18f-s.warning)/.18f,0.f,1.f);
            else if(s.kind==UnitKind::General && s.bossMove==BossAttack::Charge)
                attackPose=-.95f;
            else
                attackPose=-1.35f + 2.8f*clamp((.15f-s.warning)/.15f,0.f,1.f);
        } else if(s.vulnerable>0){
            attackPose=1.18f;
        }
        float reach = s.kind==UnitKind::General ? 2.55f : (s.kind==UnitKind::Captain ? 1.85f : 1.4f);
        bool moving = g.engaged && s.hp>0 && s.warning<=0 && s.stun<=0 && s.vulnerable<=0;
        fighter(m,s.pos,s.yaw,s.height,s.fallen,attackPose,false,HeroStyle::Guandao,s.kind,s.shield,s.guardBroken>0,
                s.flash>0?(s.blocked?2:1):0,moving?.65f:0.f,g.time,s.warning>0,reach,false);
    }

    // Flying enemy arrows
    for(const auto &pr:g.projectiles){
        if(!pr.active) continue;
        Vec dir=forward(pr.yaw);
        Point tail{pr.pos.x-dir.x*.48f, pr.pos.y-dir.y*.48f, 1.22f};
        Point head{pr.pos.x+dir.x*.32f, pr.pos.y+dir.y*.32f, 1.22f};
        Point tip{pr.pos.x+dir.x*.52f,  pr.pos.y+dir.y*.52f,  1.22f};
        m.pillar(tail,head,.026f,.026f,5,0xc49c62);
        m.pillar(head,tip,.062f,.008f,4,0xdfe6eb);
        m.pillar({pr.pos.x-dir.x*1.15f,pr.pos.y-dir.y*1.15f,1.22f},tail,.012f,.022f,4,0xffb36b);
    }

    float blade=.67f;
    bool attacking = g.move!=Move::Idle && g.move!=Move::Dodge && g.move!=Move::Guard;
    if(g.move==Move::Guard){
        blade = -.92f;
        bool parryWin = g.elapsed <= .22f;
        groundArc(m,g.pos,g.yaw,-1.15f,1.15f,.68f,.84f,12,parryWin?0x8bfaf0:0x6e9cc4,.045f);
    } else if(g.move==Move::Musou){
        Swing total=g.heroSwing(Move::Musou);
        int pCount=musouPhaseCount(g.heroStyle);
        float pLen=musouPhaseLen(g.heroStyle);
        int ph=clamp(int((g.elapsed-total.prep)/pLen),0,pCount-1);
        Swing sl=musouSlice(ph,g.heroStyle);
        float subT=clamp((g.elapsed-(total.prep+ph*pLen))/pLen,0.f,1.f);
        blade = sl.start + (sl.end-sl.start)*subT;
        if(g.elapsed>=total.prep && g.elapsed<=total.prep+total.active){
            for(int i=0;i<12;i++){
                float e=clamp(subT-i*.035f,0.f,1.f), f=clamp(subT-(i+1)*.035f,0.f,1.f);
                auto pt=[&](float k,float r){Vec v=g.pos+forward(g.yaw+sl.start+(sl.end-sl.start)*k)*r;return Point{v.x,v.y,1.38f};};
                m.quad(pt(e,sl.reach),pt(f,sl.reach),pt(f,sl.reach-.32f),pt(e,sl.reach-.45f),
                       i<4?0xfff2a6:(g.heroStyle==HeroStyle::TwinHalberd?0xf06d46:0xf0b24a));
            }
        }
    } else if(attacking){
        Swing a=g.heroSwing(g.move);
        float progress=clamp((g.elapsed-a.prep)/a.active,0.f,1.f);
        blade=g.elapsed<a.prep?.67f+(a.start-.67f)*g.elapsed/a.prep:a.start+(a.end-a.start)*progress;
        if(progress>0&&progress<1){
            bool heavy=(g.surgeActive||g.move==Move::Sweep||g.move==Move::Whirl||g.move==Move::Lift||g.move==Move::AirSlam);
            int steps=heavy?12:8;
            float width=heavy?.36f:.19f;
            int coreCol = g.surgeActive ? 0x9efaf0 : (heavy ? 0xfff0a8 : 0xffe6a3);
            int trailCol = g.surgeActive ? 0x3fc2ba : (g.heroStyle==HeroStyle::TwinHalberd ? 0xe06b44 : (heavy ? 0xe89b48 : 0xd9b77d));
            for(int i=0;i<steps;i++){
                float e=clamp(progress-i*.026f,0.f,1.f), f=clamp(progress-(i+1)*.026f,0.f,1.f);
                auto pt=[&](float k,float r){Vec v=g.pos+forward(g.yaw+a.start+(a.end-a.start)*k)*r;return Point{v.x,v.y,1.38f};};
                m.quad(pt(e,a.reach),pt(f,a.reach),pt(f,a.reach-.05f),pt(e,a.reach-width), i<3?coreCol:trailCol);
            }
        }
        if(showDebug){
            bool activeWin = g.elapsed>=a.prep && g.elapsed<=a.prep+a.active;
            groundArc(m,g.pos,g.yaw,a.start,a.end,a.reach+.16f,a.reach+.26f,20,activeWin?0x58e07a:0xe89a42,.04f);
        }
    }
    if(g.shockwaveTtl>0){
        float p=1.f-g.shockwaveTtl/.38f;
        float r=.7f+3.6f*p;
        groundArc(m,g.shockwavePos,0.f,-pi,pi,std::max(.2f,r-.45f),r,28,0xffe484,.08f+.18f*(1.f-p));
    }
    for(const auto &bl:g.blasts)if(bl.ttl>0){
        float p=1.f-bl.ttl/.42f;
        float r=.5f + bl.radius*p;
        int outerCol = bl.golden ? 0x8efaf0 : (bl.radius<2.6f ? 0xe0b25c : 0xff7a33);
        int innerCol = bl.golden ? 0xffe88c : 0xffe17d;
        groundArc(m,bl.pos,0.f,-pi,pi,std::max(.15f,r-.65f),r,24,outerCol,.10f+.35f*(1.f-p));
        groundArc(m,bl.pos,0.f,-pi,pi,0.f,r*.55f,16,innerCol,.16f*(1.f-p));
    }
    bool heroGlow = (g.musou>=Training::maxMusou || g.move==Move::Musou || g.perfectTimer>0);
    fighter(m,g.pos,g.yaw,0,g.hp<=0?1.f:0,blade,true,g.heroStyle,UnitKind::Infantry,false,false,
            g.hurt>.45f?1:0,g.walking?1.f:0,g.time,false,2.55f,heroGlow);
    for(const auto &v:g.impacts)if(v.ttl>0){
        float f=1-v.ttl/.24f;
        int sparks = v.heavy ? 8 : 6;
        for(int i=0;i<sparks;i++){
            Vec d=forward(i*(2*pi/sparks));float r=.15f+(.57f+(v.heavy?.26f:0.f))*f;
            Point tip{v.pos.x+d.x*r,v.pos.y+d.y*r,1.12f+.34f*f};
            int col = v.metal ? 0xace4ff : (v.heavy ? 0xffbe55 : 0xffdf87);
            m.tri(tip,tip+Point{-.05f,-.035f,.11f},tip+Point{d.x*.21f,d.y*.21f,.22f},col);
        }
    }
}
}

