// Exercise the real event handler, animation phases, scoring and rendering.
#define SDL_MAIN_HANDLED
#define main gemfallMain
#include "../src/main.cpp"
#undef main

void require(bool ok, const char *message) {
    if (!ok) {
        std::cerr << message << ": " << SDL_GetError() << '\n';
        std::exit(1);
    }
}
Board patterned() {
    Board board{};
    for (int i = 0; i < N * N; ++i)
        board[i] = (i / N + i % N) % Types;
    return board;
}
void pressKey(Game &g, SDL_Keycode key, bool repeat = false) {
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.key = key;
    e.key.repeat = repeat;
    require(SDL_PushEvent(&e), "Push key event");
    g.events();
}
void pressF4(Game &g, bool repeat = false) {
    pressKey(g, SDLK_F4, repeat);
}
int main() {
    SDL_SetMainReady();
    require(SDL_Init(SDL_INIT_VIDEO), "Initialize SDL");
    Game g;
    g.rng.seed(42);
    require(SDL_CreateWindowAndRenderer("Rainbow tests", int(W), int(H), SDL_WINDOW_HIDDEN,
                                       &g.win, &g.ren), "Create renderer");
    SDL_SetRenderDrawBlendMode(g.ren, SDL_BLENDMODE_BLEND);
    g.initEffects();
    for (auto detail : {DetailLevel::Low, DetailLevel::Medium, DetailLevel::High}) {
        g.detail = detail;
        g.start();
        g.state(Phase::Idle);
        pressKey(g, SDLK_F3);
        require(std::ranges::count(g.b, Bomb) == (DebugKeysEnabled ? 1 : 0), "F3 follows debug toggle");
        auto debugBoard = g.b;
        pressKey(g, SDLK_F3, true);
        require(g.b == debugBoard, "Held F3 does not repeat");
        g.state(Phase::Fall);
        pressKey(g, SDLK_F3);
        require(g.b == debugBoard, "F3 ignores an animating board");

        // Four-gem swaps award bombs in both orientations.
        for (bool vertical : {false, true}) {
            g.start();
            g.state(Phase::Idle);
            g.b = patterned();
            int step = vertical ? N : 1;
            for (int i = 0; i < 4; ++i) g.b[i * step] = 7;
            int destination = 2 * step, source = destination + (vertical ? 1 : N);
            g.b[destination] = 2;
            g.b[source] = 7;
            g.selected = source;
            g.cursor = destination;
            g.select();
            g.update(.18f);
            require(g.phase == Phase::Pop && g.rewardCell == destination && g.rewardType == Bomb,
                    "Four-gem swap awards bomb at destination");
            require(g.score == 4, "Four matched gems score normally");
            g.update(.19f);
            int landing = vertical ? 3 * N : destination;
            require(g.b[landing] == Bomb && std::ranges::count(g.b, Bomb) == 1,
                    "Bomb reward survives gravity and falls into cleared spaces");
            g.render();
        }
        // Mouse clicks and keyboard selection both detonate; edge blasts stay on board.
        for (int origin : {27, 0, 7, 56, 63, 3}) {
            g.start();
            g.b = patterned();
            g.b[origin] = Bomb;
            auto expected = bombTargets(g.b, origin);
            int count = int(std::ranges::count(expected, true));
            g.state(Phase::Idle);
            g.selected = 45; // Clicking a bomb overrides an existing selection.
            g.cursor = origin;
            g.render();
            if (origin == 27) {
                SDL_Event e{};
                e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
                e.button.button = SDL_BUTTON_LEFT;
                e.button.x = g.gx(origin);
                e.button.y = g.gy(origin);
                require(SDL_PushEvent(&e), "Push bomb click");
                g.events();
            } else
                pressKey(g, SDLK_SPACE);
            require(g.phase == Phase::Pop && g.marked == expected && g.selected == -1,
                    "One press detonates the bomb and its immediate neighbors");
            require(g.score == count && int(g.explosions.size()) == count,
                    "Bomb and neighbors each explode and score once");
            require(g.rewardCell == -1 && g.suppressSpecialRewards,
                    "Bomb blast does not award another special gem");
            g.render();
            g.update(.19f);
            require(std::ranges::all_of(g.b, ordinary), "Consumed bomb is replaced during refill");
            g.b = patterned();
            for (int i = 0; i < 4; ++i) g.b[i] = 7;
            g.update(.28f);
            require(g.phase == Phase::Pop && g.rewardCell == -1, "Bomb cascades do not create more bombs");
            g.update(.19f);
            g.b = fresh(g.rng);
            g.check();
            require(!g.suppressSpecialRewards, "Bomb suppression resets once settled");
        }
        g.start();
        g.state(Phase::Idle);
        pressF4(g);
        require(std::ranges::count(g.b, Rainbow) == (DebugKeysEnabled ? 1 : 0), "F4 follows debug toggle");
        auto before = g.b;
        pressF4(g, true);
        require(g.b == before, "Held F4 does not repeatedly add rainbows");
        g.state(Phase::Fall);
        pressF4(g);
        require(g.b == before, "F4 ignores an animating board");
        g.state(Phase::Idle);
        auto c1 = g.gemColor(Rainbow);
        g.elapsed += .6f;
        auto c2 = g.gemColor(Rainbow);
        require(c1.r != c2.r && c1.g != c2.g, "Rainbow color changes over time");
        g.render();

        // A swap creates a five-gem row, and its reward survives collapse.
        g.b = patterned();
        for (int i = 0; i < 5; ++i) g.b[i] = 7;
        g.b[2] = 2;
        g.b[10] = 7;
        g.selected = 10;
        g.cursor = 2;
        g.select();
        require(g.phase == Phase::Swap, "Start ordinary swap");
        g.update(.18f);
        require(g.phase == Phase::Pop && g.rewardCell == 2, "Swap awards rainbow at destination");
        require(g.score == 5 && g.explosions.size() == 5, "All five gems explode and score");
        g.render();
        g.update(.19f);
        require(g.phase == Phase::Fall && g.b[2] == Rainbow, "Reward survives gravity");
        require(std::ranges::count(g.b, Rainbow) == 1, "Only one reward is created");
        g.render();

        for (bool reverse : {false, true}) {
            g.start();
            g.b = patterned();
            g.b[0] = g.b[63] = Rainbow;
            const int type = g.b[1];
            const int targets = int(std::ranges::count(g.b, type));
            g.state(Phase::Idle);
            g.selected = reverse ? 1 : 0;
            g.cursor = reverse ? 0 : 1;
            g.select();
            g.update(.18f);
            require(g.phase == Phase::Lightning && g.lightningOrigin == 1, "Rainbow swap activates from destination in either direction");
            require(int(g.lightning.size()) == targets, "A lightning bolt reaches every target");
            require(g.score == 0 && g.explosions.empty(), "Lightning precedes explosions");
            for (const auto &bolt : g.lightning) {
                require(bolt.points.front().x == g.gx(1) && bolt.points.front().y == g.gy(1), "Bolts share activation origin");
                auto end = bolt.points.back();
                int cell = int((end.y - BY) / S) * N + int((end.x - BX) / S);
                require(g.b[cell] == type && g.marked[cell], "Bolt endpoint is a selected-color gem");
            }
            pressF4(g);
            require(std::ranges::count(g.b, Rainbow) == 2, "F4 ignores lightning animation");
            g.update(.17f);
            g.render();
            g.update(.16f);
            require(g.phase == Phase::Pop && g.score == targets + 1, "Lightning consumes and scores source and targets");
            require(int(g.explosions.size()) == targets + 1, "All lightning targets explode");
            require(g.rewardCell == -1, "Lightning never earns a reward");
            g.render();
            g.update(.19f);
            require(std::ranges::count(g.b, Rainbow) == 1 && g.b[63] == Rainbow, "Other rainbow survives and no new rainbow appears");
            require(g.lightning.empty(), "Lightning ends before gravity");

            // Force a five-gem cascade after the lightning clear.
            g.b = patterned();
            for (int i = 0; i < 5; ++i) g.b[i] = 7;
            g.update(.28f);
            require(g.phase == Phase::Pop && g.rewardCell == -1, "Lightning cascade cannot earn rainbow");
            require(g.score == targets + 1 + 10, "Cascade uses normal combo scoring");
            g.update(.19f);
            require(std::ranges::count(g.b, Rainbow) == 0, "Suppressed cascade creates no rainbow");
            g.b = fresh(g.rng);
            g.check();
            require(g.phase == Phase::Idle && !g.suppressSpecialRewards, "Reward suppression resets after cascade settles");
            g.b = patterned();
            for (int i = 0; i < 5; ++i) g.b[i] = 7;
            g.check();
            require(g.rewardCell >= 0, "Later ordinary matches earn rewards again");
        }
    }
    g.start();
    require(g.lightning.empty() && g.rewardCell == -1 && !g.suppressSpecialRewards,
            "Restart clears special state");
    g.fluid.destroy();
    SDL_DestroyTexture(g.softGlow);
    SDL_DestroyRenderer(g.ren);
    SDL_DestroyWindow(g.win);
    SDL_Quit();
    std::cout << "Bomb and rainbow gameplay tests passed at all detail levels\n";
}
