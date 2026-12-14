// A small, repeatable steering example. The knight moves right at constant
// speed. No game, damage model, or frame capture is involved.
#define MEGA 1
#include "mega-satan.hpp"
#include <cstdio>

int main() {
    using namespace heart;
    MegaPilot pilot;
    Unit knight{41, 0, 8, 0, 4, {136, 520}, {5, 0}, 13, 20, 0, 0};
    View view{{{320, 520}, {}}, 0, {knight}};
    constexpr const char* move[]{"stay", "left", "right", "up", "down",
                                 "up-left", "up-right", "down-left", "down-right"};
    constexpr const char* fire[]{"hold", "left", "right", "up", "down"};
    int rearAimFrames = 0;
    float closest = 1000;
    std::puts("Frame    Player x,y    Knight x    Movement     Aim     Behind and aligned");
    for (int frame = 0; frame < 150; ++frame) {
        view.frame = frame;
        Unit& foe = view.entities[0];
        Keys input = pilot.decide(view);
        Vec offset = view.player.pos - foe.pos;
        closest = std::min(closest, offset.length());
        bool aligned = offset.x < -60 && std::abs(offset.y) < 17 && input.fire == 2;
        if (frame % 10 == 0 || (aligned && !rearAimFrames)) {
            std::printf("%5d  %6.1f,%5.1f    %7.1f    %-10s   %-6s  %s\n",
                        frame, view.player.pos.x, view.player.pos.y, foe.pos.x,
                        move[input.move], fire[input.fire], aligned ? "yes" : "-");
        }
        rearAimFrames += aligned;
        view.player = Pilot::advance(view.player, dirs[input.move]);
        foe.pos = foe.pos + foe.vel * 0.5f;
    }
    std::printf("Closest approach %.1f room units. Aimed from behind for %d frames.\n",
                closest, rearAimFrames);
    return closest > 30 && rearAimFrames > 16 ? 0 : 1;
}
