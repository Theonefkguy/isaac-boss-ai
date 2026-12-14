# Controller interface

The policies live in the `heart` namespace and use C++17. Start with [pilot.hpp](../src/pilot.hpp) and [the knight example](../examples/knight.cpp). The controller is stateful. Construct it once per encounter and reuse it across observations.

## One observation in, two directions out

```cpp
#include "pilot.hpp"
#include <iostream>

int main() {
    heart::Pilot pilot;
    heart::View view;
    view.player = {{320, 380}, {0, 0}};
    view.frame = 0;
    view.entities.push_back({78, 0, 8, 1, 4, {320, 280}, {}, 35, 950, 0, 0});
    const heart::Keys keys = pilot.decide(view);
    std::cout << keys.move << " " << keys.fire << "\n";
}
```

With the example saved as `heart.cpp`, run `c++ -std=c++17 -Isrc heart.cpp -o heart && ./heart` from the repository root. The second number is 3, meaning fire upward at the Heart.

Use the concrete controller type listed in the [results table](../README.md#six-recorded-wins). Some policies have their own search procedure and `decide` is not virtual. Calling through a base reference can silently select the wrong search.

## Observation conventions

| Field | Meaning |
| --- | --- |
| `View.frame` | Display frames since room entry, starting at 0. The recorded runs use 60 per second. |
| `View.player` | A position in room coordinates and velocity per display frame. Positive x points right, positive y down. |
| `View.entities` | All relevant enemies, player tears, hostile projectiles, beams, bombs and effects for the current frame. |
| `Unit.type`, `variant` | Entity identifiers from Rebirth. For example, type 102 has variant 0 for Isaac and 1 for Blue Baby. |
| `Unit.state`, `age`, `coll` | State ID, state age in logic ticks and collision class. A winding-up enemy can threaten Isaac before it becomes solid. |
| `Unit.pos`, `vel` | Room position and velocity per logic tick. A normal logic tick spans two display frames. |
| `Unit.radius`, `hp`, `damage`, `angle` | Collision radius, observed HP, contact or tear damage, and angle in degrees. |
| `Unit.token` | Stable integer identity for an object's lifetime. Give simultaneous projectiles distinct IDs. Reuse the same one across frames. |

For the five standard rooms, the planner limits Isaac's center to x = 70–570 and y = 150–410. For Mega Satan, define `MEGA=1` before including the headers and use y = 350–690. The definition changes the shared planner. Keep the macro consistent across all translation units in an executable. The tests build separate executables for this reason.

## Controls

| Code | Move | Fire |
| ---: | --- | --- |
| 0 | Stay | Release |
| 1 | Left | Left |
| 2 | Right | Right |
| 3 | Up | Up |
| 4 | Down | Down |
| 5 | Up-left | — |
| 6 | Up-right | — |
| 7 | Down-left | — |
| 8 | Down-right | — |

Apply the chosen directions for one display frame. Release inputs when a fight ends. Feed the next actual observation back into the same controller. The example uses `Pilot::advance` for a short offline prediction. A live integration should read the next player position from the game.

## What the original adapter supplied

- The adapter read game state directly. It did not infer positions from pixels. Each fight started in the selected room on an isolated save.
- It estimated a shot when a new ordinary tear was within 23 room units of Isaac and more than eight frames had elapsed since the last estimate. Updating `pilot.shot` with that frame helps the planner line up the next tear.
- It checked starting hearts, items, tear type and 3.5 damage. Enemy attacks can damage other enemies. Changes in boss HP alone cannot establish Isaac's hit count.
- The controller only produces movement and fire directions. Tracking the boss count, surviving remaining enemies and recognizing the ending were separate adapter responsibilities.

## Interpreting the results

[The CSV](../results/wins.csv) contains selected successful runs only. Divide a frame index by 60 to get elapsed seconds on the recording. The space-separated damage frames are the first observations after a loss of health. An empty field means Isaac took no damage.

The defeat frame marks the recorded boss defeat, or the skull's final HP loss for Mega Satan. The clear frame records when the local controller accepted the encounter as complete. Blue Baby and The Lamb require 60 consecutive frames without remaining enemies or projectiles. Mega Satan hands control directly to the ending. Estimated tears cover the whole encounter through the clear frame.
