#include "Game.h"
#include <iostream>

// Контрольное прохождение обычными ходами без подмены карты.
int tests(){
    Game g;
    auto walk=[&](int x,int y){
        Point target{x,y};
        for(int n=0;n<160&&!(g.head()==target);n++){
            Point a=g.head();
            Point d=a.x==x?Point{0,y>a.y?1:-1}:Point{x>a.x?1:-1,0};
            if(!g.move(d)||g.dead){
                std::cerr<<"Stopped at "<<a.x<<","<<a.y<<" toward "<<x<<","<<y<<"\n";return false;
            }
        }
        return g.head()==target;
    };
    g.act('E');if(g.won||!g.guide)return 15;
    if(!walk(80,50)||!walk(53,50)||!walk(53,35)||!walk(10,35)||!walk(10,58)||g.keys!=1)return 1;
    g.act('R');
    if(!walk(30,34)||!walk(33,34)||!walk(33,35)||!walk(53,35)||!walk(53,50)||!walk(80,50)||!walk(80,68)||!walk(96,68)||!walk(96,78)||!walk(80,78)||!walk(80,91)||g.keys!=3)return 2;
    g.act('R');
    if(!walk(80,50)||!walk(97,50))return 3;
    g.act('E');
    if(!walk(120,50)||!walk(120,22)||!walk(147,22)||g.keys!=7)return 4;
    g.act('R');
    g.act('E');if(g.won)return 5;
    if(!walk(120,50)||!walk(80,50)||g.won||g.guide)return 6;
    g.act('E');if(!g.won)return 16;
    Game h;
    if(h.move({1,0})||h.light[indexOf({70,50})])return 7;
    h.skills=3;h.act('F');if(!h.light[indexOf({70,50})])return 8;
    h.known=3;h.toggle(0);h.toggle(1);if(h.active!=1)return 9;
    h.act('Q');h.act('Q');h.hit();h.invul=0;h.hit();if(!h.dead)return 10;
    h.act(13);if(h.dead||h.length()!=5)return 11;
    for(int i=0;i<N;i++)if(h.map.cells[i]=='S'){
        h.spawn={i%W,i/W};h.respawn();
        for(auto p:h.body)if(h.map.at(p)=='#')return 12;
    }
    // Временный файл для проверки, сохранение игрока не затрагивается.
    if(!g.save(true))return 13;
    Game restored;
    if(!restored.load(true)||restored.keys!=7||restored.skills!=g.skills||
        restored.map.cells!=g.map.cells||!(restored.head()==g.spawn))return 14;
    Game guided;
    for(int step=0;step<800&&!guided.won;step++){
        Point a=guided.head();
        if(guided.dead){std::cerr<<"death "<<a.x<<","<<a.y<<"\n";return 17;}
        if(guided.map.at(a)=='%'&&guided.keys==7){guided.act('E');break;}
        if(guided.map.at(a)=='&')guided.act('E');
        Point d=guided.guide=='<'?Point{-1,0}:guided.guide=='>'?Point{1,0}:guided.guide=='^'?Point{0,-1}:Point{0,1};
        if(guided.map.at(a+d)=='|'&&guided.length()>5&&(guided.skills&1)){guided.act('Q');continue;}
        if(!guided.guide||!guided.move(d)){
            std::cerr<<"guide stopped "<<a.x<<","<<a.y<<" keys "<<guided.keys<<" len "<<guided.length()<<"\n";return 18;
        }
    }
    if(!guided.won){std::cerr<<"loop "<<guided.head().x<<","<<guided.head().y<<" keys "<<guided.keys<<"\n";return 19;}
    std::cout<<"PASS: three keys, central bomb, fog, perks, death, respawn and save/load\n";
    return 0;
}
