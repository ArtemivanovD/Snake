#include "game.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <stdexcept>

Game::Game(const Level& level) : board(level) {
    std::array<Point, 10> parts{};
    if (board.reverses < 0 || board.jumps < 0 || board.cuts < 0) throw std::invalid_argument("Negative ability charges");
    int length = 0;
    bool used[10]{};
    if (board.map.empty() || board.map.size() > 50 || board.map.front().empty() ||
        board.map.front().size() > 50)
        throw std::invalid_argument("Invalid map size");
    for (int y = 0; y < static_cast<int>(board.map.size()); ++y) {
        auto& row = board.map[y];
        if (row.size() != board.map.front().size()) throw std::invalid_argument("Unequal row widths");
        for (int x = 0; x < static_cast<int>(row.size()); ++x) {
            char& tile = row[x];
            if (tile != '~' && tile != 'X' && tile != '#' && tile != '.' && tile != '*' && !(tile >= '0' && tile <= '9'))
                throw std::invalid_argument("Unknown map symbol");
            if (tile == '*') ++apples;
            if (tile >= '0' && tile <= '9') {
                if (used[tile - '0']) throw std::invalid_argument("Repeated snake segment");
                used[tile - '0'] = true;
                parts[tile - '0'] = {x, y};
                ++length;
                tile = '.';
            }
        }
    }
    if (length < 2 || !apples) throw std::invalid_argument("Missing snake or apples");
    for (int i = 0; i < length; ++i) {
        if (!used[i] || (i && std::abs(parts[i].x-parts[i-1].x) + std::abs(parts[i].y-parts[i-1].y) != 1))
            throw std::invalid_argument("Invalid snake layout");
    }
    snake.assign(parts.begin(), parts.begin() + length);
    direction = outward();
}

Point Game::outward() const {
    int dx = snake[0].x - snake[1].x;
    int dy = snake[0].y - snake[1].y;
    return {(dx > 0) - (dx < 0), (dy > 0) - (dy < 0)};
}

void Game::move(Point dir, bool jump) {
    if (lost || (!arenaBattle && apples == 0)) return;
    if (!(dir == Point{1,0} || dir == Point{-1,0} || dir == Point{0,1} || dir == Point{0,-1})) return;
    Point facing = outward();
    if (dir.x == -facing.x && dir.y == -facing.y) {
        message = L"Нельзя повернуть назад. Используй разворот.";
        return;
    }
    if (jump && board.jumps == 0) { message = L"Прыжки закончились."; return; }
    int distance = jump ? 2 : 1;
    Point next{snake.front().x + dir.x * distance, snake.front().y + dir.y * distance};
    bool inside = next.y >= 0 && next.y < static_cast<int>(board.map.size()) &&
        next.x >= 0 && next.x < static_cast<int>(board.map[next.y].size());
    char tile = inside ? board.map[next.y][next.x] : '#';
    bool grows = tile == '*';
    auto end = grows ? snake.end() : snake.end() - 1;
    if (tile == '#' || tile == 'X' || std::find(snake.begin(), end, next) != end) {
        lost = !jump && !god;
        message = god ? L"Режим бога: удар поглощён." : jump ? L"Нет места для приземления. Заряд сохранён." : L"Столкновение. Нажми R, чтобы попробовать снова.";
        return;
    }
    if (jump) --board.jumps;
    if (grows) { --apples; board.map[next.y][next.x] = '.'; }
    else snake.pop_back();
    snake.push_front(next);
    direction = dir;
    message.clear();
}

void Game::reverse() {
    if (lost || (!arenaBattle && !apples)) return;
    if (!board.reverses) { message = L"Развороты закончились."; return; }
    std::reverse(snake.begin(), snake.end());
    direction = outward();
    --board.reverses;
    message = L"Голова и хвост поменялись местами.";
}

void Game::cut() {
    if (lost || (!arenaBattle && !apples)) return;
    if (!board.cuts) { message = L"Сбросы закончились."; return; }
    if (snake.size() < 5) { message = L"Для сброса нужно хотя бы пять сегментов."; return; }
    snake.resize(snake.size() - 3);
    --board.cuts;
    message = L"Три последних сегмента сброшены.";
}
void Game::shiftTerrain() {
    for (int y = 0; y < static_cast<int>(board.map.size()); ++y) {
        for (int x = 0; x < static_cast<int>(board.map[y].size()); ++x) {
            char& tile = board.map[y][x];
            if (tile == 'X') tile = '~';
            else if (tile == '~' && std::find(snake.begin(), snake.end(), Point{x,y}) == snake.end())
                tile = 'X';
        }
    }
}