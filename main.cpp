#include "gcrt/frontend.hpp"
int main(int argc, char** argv) {
    gcrt::GameInfo game{"Tales of Symphonia", 480, {}};
    game.config = "disc1.cfg";
    game.exact_translation = true;
    return gcrt::run_frontend(game, argc, argv);
}
