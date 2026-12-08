#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <random>
#include <iostream>
#include <exception>
#include "game.hpp"

namespace {
constexpr int moveMs = 150, bulletMs = 120;

struct Screen {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO info{};
    std::vector<std::wstring> lines;
    std::vector<CHAR_INFO> buffer;
    int w = 0, h = 0;

    bool begin() {
        if (!GetConsoleScreenBufferInfo(out, &info)) return false;
        w = info.srWindow.Right - info.srWindow.Left + 1;
        h = info.srWindow.Bottom - info.srWindow.Top + 1;
        lines.clear();
        return true;
    }
    void draw() {
        const auto rows = static_cast<short>(std::min(h, 58));
        const auto cols = static_cast<short>(std::min(w, 120));
        buffer.resize(rows * cols);
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < cols; ++x) {
                auto& cell = buffer[y * cols + x];
                cell.Char.UnicodeChar = y < int(lines.size()) && x < int(lines[y].size()) ? lines[y][x] : L' ';
                cell.Attributes = info.wAttributes;
            }
        }
        SMALL_RECT dest = info.srWindow;
        dest.Right = dest.Left + cols - 1;
        dest.Bottom = dest.Top + rows - 1;
        WriteConsoleOutputW(out, buffer.data(), {cols,rows}, {0,0}, &dest);
    }
};

struct Coil {
    ULONGLONG until = 0, ready = 0;
    bool active(ULONGLONG now) const { return now < until; }
    bool activate(ULONGLONG now) {
        if (now < ready) return false;
        until = now + 2000;
        ready = now + 7000;
        return true;
    }
    size_t visible(size_t length, ULONGLONG now) const {
        if (!active(now)) return length;
        auto folded = std::min({2000ULL-(until-now), until-now, 350ULL});
        return length - (length-1)*folded/350;
    }
};

struct Sniper {
    int column = 3, patrolDirection = 1;
    bool aiming = false;
    ULONGLONG patrolAt, fireAt = 0;
    static int restMs() {
        static std::mt19937 rng(std::random_device{}());
        return std::uniform_int_distribution<int>(1800, 4700)(rng);
    }
    Coil coil;
    int hp = 3, points = 0, code = 0;
    struct Shot {
        Point position, direction;
        bool rocket;
        ULONGLONG step;
    };
    std::vector<Shot> shots;
    ULONGLONG nextLaunch = 0;
    bool secret(int key) {
        const char* word = "WIN";
        code = key == word[code] ? code+1 : int(key=='W');
        if (code != 3) return false;
        code = 0;
        return true;
    }
    void launch(Game& g, bool rocket, ULONGLONG now) {
        if (now < nextLaunch || (rocket && !g.god)) return;
        if (!rocket && points < 20) {
            g.message=L"Граната стоит 20 очков. Яблоко даёт 10.";
            return;
        }
        if (!rocket) points -= 20;
        shots.push_back({g.snake.front(),g.direction,rocket,now+80});
        nextLaunch=now+200;
    }
    void advanceShots(Game& g, ULONGLONG now) {
        const int size=int(g.board.map.size());
        for (auto shot=shots.begin(); shot!=shots.end();) {
            bool done=false;
            while (!done && hp && now>=shot->step) {
                shot->step+=80;
                Point& p=shot->position;
                if (shot->rocket) {
                    p.x+=shot->direction.x;
                    p.y+=shot->direction.y;
                } else {
                    p.x += (column > p.x) - (column < p.x);
                    const int targetY=-1;
                    p.y+=(targetY>p.y)-(targetY<p.y);
                }
                if (p.x==column && p.y==-1) {
                    hp=shot->rocket ? 0 : hp-1;
                    done=true;
                    g.message=L"Попадание по снайперу!";
                } else if (p.y < (shot->rocket ? 0 : -1) || p.y>=size || p.x>=size || p.x<0) {
                    done=true;
                } else if (shot->rocket) {
                    auto& tile=g.board.map[p.y][p.x];
                    if (tile=='*') --g.apples;
                    tile='.';
                    if (p==bullet) bullet.x=-1;
                }
            }
            if (done) shot=shots.erase(shot);
            else ++shot;
        }
    }
    Point bullet{-1,0};
    ULONGLONG nextShot, nextStep = 0;
    explicit Sniper(ULONGLONG now) : patrolAt(now+160), nextShot(now+restMs()) {}
    void hit(Game& g, ULONGLONG now) {
        auto end = g.snake.begin() + coil.visible(g.snake.size(),now);
        if (bullet.x < 0 || std::find(g.snake.begin(),end,bullet) == end) return;
        if (g.god) { bullet.x=-1; return; }
        if (coil.active(now)) {
            bullet.x = -1;
            g.message = L"Клубок отбил снаряд!";
        } else
            g.lost = true;
    }
    void update(Game& g, ULONGLONG now) {
        const int last = int(g.board.map.front().size())-1;
        const int target = g.snake.front().x;
        const bool hunting = now >= nextShot && bullet.x < 0;
        if (aiming) {
            if (now >= fireAt) {
                bullet = {column,0};
                hit(g,now);
                nextStep = now + bulletMs;
                nextShot = now + restMs();
                aiming = false;
                patrolAt = now + 160;
            }
        } else if (hunting && column == target) {
            aiming = true;
            fireAt = now + 550;
        } else if (now >= patrolAt) {
            if (hunting) patrolDirection = target > column ? 1 : -1;
            if (column == 0) patrolDirection = 1;
            if (column == last) patrolDirection = -1;
            column += patrolDirection;
            patrolAt = now + (hunting ? 100 : 160);
        }
        while (bullet.x >= 0 && !g.lost && now >= nextStep) {
            if (++bullet.y >= int(g.board.map.size())) bullet.x = -1;
            hit(g,nextStep);
            nextStep += bulletMs;
        }
    }
};

void banner(Screen& s, bool pulse, bool won) {
        const std::vector<std::wstring> victory = {
        L"|   |  .-.  |   |     |   | --- |   |",
        L" | |  |   | |   |     |   |  |  ||  |",
        L"  |   |   | |   |     | | |  |  | | |",
        L"  |   |   | |   |     || ||  |  |  ||",
        L"  |    .-.   .-.      |   | --- |   |"
    };
    const std::vector<std::wstring> art = won ? victory : std::vector<std::wstring>{
        L" .---  .-.  |   | .---     .-.  |   | .--- .--.",
        L" |    |   | || || |       |   | |   | |    |  |",
        L" | -- |---| | | | |--     |   | |   | |--  |--.",
        L" |  | |   | |   | |       |   |  | |  |    |  |",
        L" .--. |   | |   | .---     .-.    .   .--- |   |"
    };
    int width = 0;
    for (const auto& line : art) width = std::max(width,int(line.size()));
    const bool stacked = s.w < width;
    const int groups = stacked ? 2 : 1;
    s.lines.resize(std::max(0,(std::min(s.h,58)-groups*6-2)/2));
    for (int group=0; group<groups; ++group) {
        for (auto line : art) {
            if (stacked) line = group ? line.substr(won ? 22 : 24) : line.substr(0,won ? 17 : 22);
            if (pulse) std::replace(line.begin(),line.end(),L'-',L'.');
            s.lines.push_back(std::wstring(std::max(0,(std::min(s.w,120)-int(line.size()))/2),L' ') + line);
        }
    }
    s.lines.push_back(L"");
    s.lines.push_back(won ? L"You Win!   [Enter] Новая арена   [Esc] Выход" : L"Game Over   [R] Повторить   [Esc] Выход");
}

void show(Screen& s,const Game& g,int stage,int arena,int collected,const Sniper& sniper,
          ULONGLONG now, ULONGLONG death) {
    if (!s.begin()) return;
    bool pulse = (now/300)%2 != 0;
    int size = int(g.board.map.size()), width = int(g.board.map.front().size());
    int decay = death ? int(std::min<ULONGLONG>(100, (now-death)/25)) : 0;
    if (!sniper.hp || (death && decay >= size+width)) {
        banner(s,pulse,!sniper.hp);
        s.draw();
        return;
    }
    Point head = g.snake.front(), tail = g.snake.back();
    s.lines.push_back(arena ? L"Арена " + std::to_wstring(arena) + L" | " + std::to_wstring(size)
        + L"x" + std::to_wstring(size) + L" | Яблок: " + std::to_wstring(g.apples)
        + (size < 50 ? L" | Рост: "+std::to_wstring(collected%3)+L"/3" : L"") :
        L"Обучение " + std::to_wstring(stage+1) + L" | " + g.board.name);
    s.lines.push_back(arena ? std::wstring(sniper.aiming ? L"ПРИЦЕЛ! " : L"▼ ") +
        std::to_wstring(sniper.column+1)+L"   Снайпер "+std::to_wstring(sniper.hp)+
        L"/3 HP   Очки: "+std::to_wstring(sniper.points)+L"   [G] Граната: 20" : g.board.hint);
    auto field = g.board.map;
    for (const auto& shot : sniper.shots) {
        Point p=shot.position;
        if (p.y>=0) field[p.y][p.x]=shot.rocket ? '%' : 'G';
    }
    const bool coiled = arena && sniper.coil.active(now);
    size_t visible = sniper.coil.visible(g.snake.size(),now);
    for (size_t i=0; i<visible; ++i) {
        Point p = g.snake[i];
        field[p.y][p.x] = pulse ? '-' : '=';
    }
    if (!coiled) field[tail.y][tail.x] = pulse ? 'O' : 'o';
    int spacing = s.w >= width*2+3 ? 2 : 1;
    int rows = std::clamp(s.h-5-(arena ? 1 : 0),1,size), cols = std::clamp((s.w-3)/spacing,1,width);
    int top = std::clamp(head.y-rows/2,0,size-rows), left = std::clamp(head.x-cols/2,0,width-cols);
    if (arena) {
        std::wstring marker = L"   ";
        if (!death && sniper.column >= left && sniper.column < left+cols)
            marker += std::wstring((sniper.column-left)*spacing,L' ') + L"▼";
        s.lines.push_back(marker);
    }
    for (int y = top; y < top+rows; ++y) {
        std::wstring line = L"   ";
        for (int x = left; x < left+cols; ++x) {
            wchar_t c = field[y][x];
            if (arena && sniper.aiming && x == sniper.column && c == '.') c = L'│';
            if (c == '*' && pulse) c = '+';
            if (Point{x,y} == head) {
                Point d = g.direction;
                c = (pulse ? L"→←↓↑" : L"><v^")[d.x>0 ? 0 : d.x<0 ? 1 : d.y>0 ? 2 : 3];
            }
            if (coiled && Point{x,y} == head) c = L"@O@0"[(now/120)%4];
            if (arena && Point{x,y} == sniper.bullet) c = L'!';
            if (death && x+y < decay) c = L' ';
            else if (death && x+y < decay+3) c = pulse ? L':' : L'.';
            line += c;
            if (spacing==2) line += L' ';
        }
        s.lines.push_back(line);
    }
    s.lines.push_back(L"[Пробел] Разворот "+std::to_wstring(g.board.reverses)+L"   [E] Прыжок "+
        std::to_wstring(g.board.jumps)+L"   [Q] Сброс "+std::to_wstring(g.board.cuts));
    if (arena) s.lines.back() += L"  [C] Клубок: " + (coiled ? std::wstring(L"щит") :
        now >= sniper.coil.ready ? std::wstring(L"готов") : std::to_wstring((sniper.coil.ready-now+999)/1000)+L" с");
    s.lines.push_back(L"[WASD/стрелки] Ход   [R] Заново   [Esc] Выход");
    if (g.god) s.lines.back() += L"   [F] Ракета (режим бога)";
    s.lines.push_back(g.lost ? L"Поражение. [R] Повторить." : !arena && !g.apples ? L"Пройдено! [Enter] Дальше." :
        g.message.empty() ? L"*/+ яблоко   # стена   ! снаряд   ~ проход   X камень" : g.message);
    s.draw();
}

int keyFrom(const INPUT_RECORD& e) {
    return e.EventType == KEY_EVENT && e.Event.KeyEvent.bKeyDown ? e.Event.KeyEvent.wVirtualKeyCode : 0;
}

void play(HANDLE input, Screen& s) {
    if (!s.begin()) return;
    s.lines = {L"ЗМЕЙКА НАОБОРОТ",L"",L"[1] Пройти обучение",L"[2] Сразу на арену",L"[Esc] Выход"};
    s.draw();
    int arena=0, stage=0;
    INPUT_RECORD e{};
    DWORD count{};
    for (;;) {
        if (!ReadConsoleInputW(input,&e,1,&count) || !count) return;
        int k = keyFrom(e);
        if (k == VK_ESCAPE) return;
        if (k == '1' || k == VK_NUMPAD1) break;
        if (k == '2' || k == VK_NUMPAD2) { arena=1; break; }
    }
    Level start = arena ? makeArena() : levels.front();
    Game game(start); game.arenaBattle=arena!=0;
    int collected=0, initialCount=0, pending=0;
    ULONGLONG now=GetTickCount64(), nextMove=0, death=0, lastDraw=0;
    Sniper sniper(now);
    ULONGLONG nextTerrain = now + 5000;
    bool dirty=true;
    for (;;) {
        now = GetTickCount64();
        const int previousColumn = sniper.column;
        const bool previousAim = sniper.aiming;
        Point previousBullet = sniper.bullet;
        if (arena && !game.lost && sniper.hp) {
            if (!sniper.shots.empty()) {
                sniper.advanceShots(game,now);
                dirty=dirty || now-lastDraw>=50 || !sniper.hp;
            }
            if (sniper.hp) sniper.update(game,now);
        }
        if (arena && !game.lost && sniper.hp && now >= nextTerrain) {
            game.shiftTerrain();
            nextTerrain = now + 5000;
            dirty = true;
        }
        DWORD available=0;
        if (!GetNumberOfConsoleInputEvents(input,&available)) return;
        INPUT_RECORD event{};
        count=0;
        if (available && !ReadConsoleInputW(input,&event,1,&count)) return;
        if (count) {
            int k=keyFrom(event);
            if (k==VK_ESCAPE) return;
            if (arena && k && sniper.hp && sniper.secret(k)) {
                game.god=true;
                game.lost=false;
                death=0;
                pending=0;
                game.message=L"Режим бога включён. [F] Ракета по направлению головы.";
                dirty=true;
            }
            if (k=='R' || (k==VK_RETURN && (arena ? !sniper.hp : !game.apples) && !game.lost)) {
                if (k==VK_RETURN) {
                    if (!arena && stage+1<int(levels.size())) start=levels[++stage];
                    else {
                        ++arena;
                        start=makeArena();
                        while (start.map.size()<game.board.map.size()) growArena(start);
                        initialCount=collected;
                    }
                }
                game=Game(start); game.arenaBattle=arena!=0; collected=initialCount; sniper=Sniper(now);
                nextTerrain=now+5000; death=0; nextMove=0; pending=0; dirty=true;
                continue;
            }
            if (k && !game.lost && (arena ? sniper.hp : game.apples)) {
            if (arena && (k=='G' || (game.god && k=='F'))) { sniper.launch(game,k=='F',now); dirty=true; }
            else if (k=='C' && arena && sniper.coil.activate(now)) {
                pending=0;
                game.message=L"Клубок: щит поднят!";
                dirty=true;
            }
            else if (sniper.coil.active(now)) { /* В клубке змейка неподвижна. */ }
            else if (k==VK_SPACE) { game.reverse(); dirty=true; }
            else if (k=='Q') { game.cut(); dirty=true; }
            else if (k=='E' || k=='W' || k=='A' || k=='S' || k=='D' ||
                     (k>=VK_LEFT && k<=VK_DOWN)) pending=k;
            }
        }
        if (pending && now>=nextMove && !game.lost && (arena ? sniper.hp : game.apples)) {
            Point d = game.direction;
            switch (pending) {
            case 'W': case VK_UP: d={0,-1}; break;
            case 'S': case VK_DOWN: d={0,1}; break;
            case 'A': case VK_LEFT: d={-1,0}; break;
            case 'D': case VK_RIGHT: d={1,0}; break;
            }
            int before=game.apples;
            game.move(d,pending=='E');
            if (arena && before>game.apples) {
                sniper.points+=10;
                if (++collected%3==0) growArena(game.board);
            }
            if (arena) sniper.hit(game,now);
            nextMove=now+(arena ? moveMs : 0); pending=0; dirty=true;
        }
        if (arena && game.lost && !death) death=now;
        if ((sniper.coil.active(now) && now-lastDraw>=70) || dirty || previousColumn!=sniper.column || previousAim!=sniper.aiming || !(previousBullet==sniper.bullet) || now/300!=lastDraw/300 ||
            (death && now-death<2600 && now-lastDraw>=50)) {
            show(s,game,stage,arena,collected,sniper,now,death);
            lastDraw=now; dirty=false;
        }
        if (WaitForSingleObject(input,25)==WAIT_FAILED) return;
    }
}
}

int main() {
    Screen s;
    HANDLE input=GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode{};
    if (!GetConsoleMode(input,&mode)) return 1;
    SetConsoleMode(input,(mode|ENABLE_EXTENDED_FLAGS)&~ENABLE_QUICK_EDIT_MODE);
    CONSOLE_CURSOR_INFO cursor{};
    bool saved=GetConsoleCursorInfo(s.out,&cursor)!=0;
    if (saved) { auto hidden=cursor; hidden.bVisible=FALSE; SetConsoleCursorInfo(s.out,&hidden); }
    int result=0;
    try { play(input,s); }
    catch (const std::exception& error) { std::cerr<<"SnakeShift: "<<error.what()<<'\n'; result=1; }
    if (saved) SetConsoleCursorInfo(s.out,&cursor);
    SetConsoleMode(input,mode);
    return result;
}
