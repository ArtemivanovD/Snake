#pragma once
#include <deque>
#include <string>
#include <vector>

struct Point { int x, y; };
inline bool operator==(Point a, Point b) { return a.x == b.x && a.y == b.y; }

struct Level {
    std::wstring name, hint;
    std::vector<std::string> map;
    int reverses, jumps, cuts;
};
extern const std::vector<Level> levels;

Level makeArena();
void growArena(Level& arena);

class Game {
public:
    explicit Game(const Level& level);
    Level board;
    std::deque<Point> snake;
    Point direction;
    int apples = 0;
    bool lost = false;
    bool god = false, arenaBattle = false;
    std::wstring message;
    void move(Point dir, bool jump = false);
    void reverse();
    void cut();
    void shiftTerrain();
private:
    Point outward() const;
};