#include "game.hpp"
#include <algorithm>
#include <random>

// 0 — голова, остальные цифры задают порядок сегментов до хвоста.
const std::vector<Level> levels = {
    {L"Тупик", L"Возьми яблоко справа и поменяй голову с хвостом.",
     {"###########", "#*..210..*#", "###########"}, 1, 0, 0},
    {L"Через стену", L"Подойди к стене и перепрыгни её по направлению стрелки.",
     {"############", "#210..#..**#", "############"}, 0, 1, 0},
    {L"Узел", L"Путь перекрыт собственным телом. Освободи проход.",
     {"#######", "#2345##", "#1076*#", "###8###", "#######"}, 0, 0, 1},
    {L"Последний заряд", L"За левой стеной спрятано яблоко. Сбереги для неё прыжок.",
     {"#############", "#*.#.210.#.*#", "########...##", "#############"}, 1, 1, 1}
};
Level makeArena() {
    static std::mt19937 random(std::random_device{}());
    constexpr int size = 25;
    Level arena{L"Арена", L"Собери все яблоки. За стену можно прыгнуть по стрелке.",
                std::vector<std::string>(size, std::string(size, '.')), 5, 8, 3};
    auto& map = arena.map;
    for (int i = 0; i < size; ++i) {
        map[0][i] = map[size - 1][i] = map[i][0] = map[i][size - 1] = '#';
    }

    // Между участками всегда остаются сквозные проходы.
    // В колодец с яблоком можно впрыгнуть и продолжить прыжком прямо.
    const std::vector<std::vector<std::string>> shapes = {
        {".#.", "#*#", ".#."},
        {"###", "#*.", "###"},
        {"#..", "##.", "..."},
        {"...", "###", "..."},
        {"...", ".*.", "..."}
    };
    std::vector<int> pieces{0,0,1,1,1,2,2,2,3,3,3,3,4,4,4};
    std::shuffle(pieces.begin(), pieces.end(), random);
    std::uniform_int_distribution<int> rotation(0, 3);
    int next = 0;
    for (int by = 0; by < 4; ++by) {
        for (int bx = 0; bx < 4; ++bx) {
            if (bx == 0 && by == 0) continue;
            const auto& shape = shapes[pieces[next++]];
            const int turns = rotation(random);
            for (int y = -1; y <= 1; ++y) {
                for (int x = -1; x <= 1; ++x) {
                    int dx = x, dy = y;
                    for (int turn = 0; turn < turns; ++turn) {
                        int oldX = dx;
                        dx = -dy;
                        dy = oldX;
                    }
                    map[3 + 6 * by + dy][3 + 6 * bx + dx] = shape[y+1][x+1];
                }
            }
        }
    }
    // Подвижные камни стоят в широких проходах между участками.
    for (int y = 6; y < size-1; y += 6)
        for (int x = 4; x < size-1; x += 6)
            map[y][x] = ((x+y)/6)%2 ? '~' : 'X';
    map[3].replace(1, 3, "210");
    return arena;
}
void growArena(Level& arena) {
    auto& map = arena.map;
    if (map.size() < 3 || map.size() >= 50) return;
    for (const auto& row : map) if (row.size() != map.size()) return;
    for (auto& row : map) row.push_back('#');
    for (size_t y = 1; y + 1 < map.size(); ++y) map[y][map[y].size()-2] = '.';
    map.emplace_back(map.front().size(), '#');
    auto& opened = map[map.size()-2];
    std::fill(opened.begin()+1, opened.end()-1, '.');
    const int edge = static_cast<int>(map.size())-2;
    for (int i = 2 + edge%5; i < edge; i += 7) {
        map[edge][i] = '~';
        map[i][edge] = 'X';
    }
}
