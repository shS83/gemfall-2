#include "board.hpp"
#include <iostream>
void require(bool ok, const char* message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}
gf::Board patterned() {
    gf::Board b{};
    for (int i = 0; i < gf::N * gf::N; ++i)
        b[i] = (i / gf::N + i % gf::N) % gf::Types;
    return b;
}
int main() {
    using namespace gf;
    std::mt19937 rng(42);
    for (int i = 0; i < 1000; ++i) {
        auto b = fresh(rng);
        require(!any(matches(b)) && has_move(b), "Fresh board must be playable without matches");
        require(std::ranges::all_of(b, ordinary), "Fresh boards must contain ordinary gems only");
    }
    auto b = patterned();
    b[0] = b[2] = b[9] = 1;
    b[1] = 2;
    require(valid(b, 1, 9) && !valid(b, 0, 63), "Ordinary swap validation regressed");
    for (int count : {3, 4, 5, 6, 8}) {
        b = patterned();
        for (int i = 0; i < count; ++i) b[i] = 7;
        auto m = matches(b);
        require(std::ranges::count(m, true) == count, "Wrong match length");
        require(rainbowReward(m, true, 2) == (count > 4 ? 2 : -1), "Wrong rainbow threshold or location");
        require(bombReward(m, true, 2) == (count == 4 ? 2 : -1), "Only four gems earn a bomb");
        require(bombReward(m, false) == -1, "Special clears cannot earn bombs");
        require(rainbowReward(m, false) == -1, "Lightning chains must not earn rainbows");
        if (count > 4) {
            require(rainbowReward(m, true, 63, 1) == 1, "Reward must prefer the other swapped gem");
            require(rainbowReward(m) == 0, "Cascade reward must occupy a matched cell");
        }
    }
    b = patterned();
    for (int i : {18, 19, 20, 11, 27}) b[i] = 7;
    require(rainbowReward(matches(b)) >= 0, "Five-gem cross must earn a rainbow");
    b = patterned();
    for (int i : {0, 1, 2, 40, 41, 42}) b[i] = 7;
    require(rainbowReward(matches(b)) >= 0, "Simultaneous separate matches must earn a rainbow");
    b = patterned();
    b[0] = b[1] = b[2] = Rainbow;
    require(!any(matches(b)), "Rainbows must not form ordinary matches");
    require(!valid(b, 0, 1), "Two rainbows have no target color");
    b[1] = -1;
    require(!valid(b, 0, 1), "Rainbow cannot activate against an empty cell");
    for (int type = 0; type < Types; ++type) {
        b = patterned();
        b[0] = Rainbow;
        b[1] = type;
        b[63] = Rainbow;
        require(valid(b, 0, 1) && valid(b, 1, 0) && has_move(b), "Rainbow swaps must work in both directions");
        require(valid(b, 0, 9), "Diagonal rainbow swap must follow existing adjacency rules");
        require(!valid(b, 0, 63), "Distant rainbow swap must be rejected");
        std::swap(b[0], b[1]);
        auto m = rainbowTargets(b, 1, type);
        for (int i = 0; i < N*N; ++i)
            require(m[i] == (i == 1 || b[i] == type), "Lightning must clear exactly the chosen color and source");
        require(!m[63], "Lightning must preserve other rainbows");
    }
    require(!any(rainbowTargets(b, -1, 0)) && !any(rainbowTargets(b, 1, Rainbow)), "Invalid activation must be empty");
    b = patterned();
    for (int count = 1; count <= N*N; ++count) {
        auto before = b;
        int i = addRandomRainbow(b, rng);
        require(i >= 0 && ordinary(before[i]) && b[i] == Rainbow, "F4 must replace an ordinary gem");
        require(std::ranges::count(b, Rainbow) == count, "F4 must add exactly one rainbow");
        for (int j = 0; j < N*N; ++j)
            require(j == i || b[j] == before[j], "F4 must leave other cells unchanged");
    }
    require(addRandomRainbow(b, rng) == -1, "F4 must handle a board with no ordinary gems");
    b = patterned();
    for (int i = 0; i < 4; ++i) b[i * N] = 7;
    require(bombReward(matches(b), true, 63, 16) == 16, "Vertical four earns bomb at swapped cell");
    require(bombReward(matches(b)) == 0, "Cascade bomb occupies a matched cell");
    for (int origin = 0; origin < N * N; ++origin) {
        b = patterned();
        b[origin] = Bomb;
        auto m = bombTargets(b, origin);
        for (int i = 0; i < N * N; ++i) {
            bool inside = std::abs(i / N - origin / N) <= 1 && std::abs(i % N - origin % N) <= 1;
            require(m[i] == inside, "Bomb blast must cover only its 3x3 area, including at edges");
        }
    }
    require(!any(bombTargets(b, -1)) && !any(bombTargets(b, 64)) && !any(bombTargets(b, 0)),
            "Invalid bomb activation has no targets");
    b.fill(Bomb);
    require(!any(matches(b)) && has_move(b), "Bombs do not match but remain playable by clicking");
    require(addRandomBomb(b, rng) == -1, "F3 handles a board without ordinary gems");
    b[27] = Rainbow;
    b[28] = 3;
    require(addRandomBomb(b, rng) == 28 && b[27] == Rainbow, "F3 replaces only an ordinary gem");
    std::cout << "Board tests passed\n";
}
