#pragma once
#include <algorithm>
#include <array>
#include <deque>
#include <string>
#include <vector>
using std::wstring;
struct Point {
    int x, y;
    Point operator+(Point p) const { return {x+p.x,y+p.y}; }
    bool operator==(Point p) const { return x==p.x && y==p.y; }
};
constexpr int W=160, H=100, N=W*H;
inline int indexOf(Point p){ return p.y*W+p.x; }
inline bool inside(Point p){ return p.x>=0 && p.y>=0 && p.x<W && p.y<H; }
struct Enemy { Point p,dir; int range,steps; char kind; };
struct World {
    std::array<char,N> cells;
    std::vector<Enemy> enemies;
    World();
    char at(Point p) const {return inside(p)?cells[indexOf(p)]:'#';}
    char& tile(Point p){return cells[indexOf(p)];}
    void patrol(Point p,Point d,int range,char kind);
    const wchar_t* zone(Point p) const;
};
