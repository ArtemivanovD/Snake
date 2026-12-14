#pragma once
#include "World.h"
struct Perk { const wchar_t *name,*hint; int cost; };
extern const Perk perks[3];
struct Game {
    World map;
    std::deque<Point> body;
    Point dir{-1,0},spawn{80,52},shed{-1,-1};
    std::array<unsigned char,N> seen{},light{};
    int known=0,active=0,keys=0,skills=0,turn=0,echo=0,cool=0,guide=0;
    int noticeUntil=0,shield=0,invul=0,growth=0,remains=0,death=0;
    bool won=false,dead=false;
    wstring msg=L"Собери три ключа K и вернись к бомбе % в центре.";
    Game();
    Point head() const {return body.front();}
    int length() const {return (int)body.size();}
    bool has(int i) const {return (active&(1<<i))!=0;}
    int slots() const {return length()/3;}
    int used() const;
    int count() const {return (keys&1)+((keys>>1)&1)+((keys>>2)&1);}
    void fit();
    void toggle(int i);
    void look();
    void route();
    void respawn();
    void hit();
    void tick(bool fast);
    bool move(Point d,bool fast=false);
    void act(int key);
    bool save(bool test=false) const;
    bool load(bool test=false);
};
int play();
int tests();
