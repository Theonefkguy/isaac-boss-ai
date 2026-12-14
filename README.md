# Isaac Boss AI

Six C++17 controllers for **The Binding of Isaac: Rebirth**. Each fight starts with Isaac at **three red hearts, 3.5 damage, zero items**. The only combat inputs are movement and regular tears.

In the recorded Mega Satan fight, Isaac went 10 minutes and 40 seconds without a hit, then lost two hearts in just over two seconds. He survived the next ten minutes on one heart, including both fallen angels and the entire skull phase.

## Try the controller

The demo feeds a charging Masked Knight into the actual Mega Satan controller. Isaac has to leave the lane, turn behind the knight and shoot into its unprotected back.

![The controller sidesteps a knight, waits for it to pass, and lines up a shot from behind.](docs/knight.svg)

You need a C++17 compiler and CMake 3.16 or newer. The demo and all tests run offline without Steam, game assets or a trained model.

```sh
git clone https://github.com/Theonefkguy/isaac-boss-ai.git
cd isaac-boss-ai
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
(cd build && ctest -C Release --output-on-failure)
./build/knight-demo
```

For a multi-configuration generator, look for the executable in `build/Release/`. To run just the demo on macOS or Linux, use `c++ -std=c++17 -O2 -Isrc examples/knight.cpp -o knight-demo && ./knight-demo`.

The [demo](examples/knight.cpp) prints the positions and controls at each checkpoint. In the reference run the AI first lined up behind the knight on frame 61. It aimed at the knight from the rear for 89 of 150 frames. These are frames of aim, not a tear count.

## Six recorded wins

Each row describes one successful boss encounter on normal difficulty in the Mac Steam build of Rebirth v1.05, using seed `6L1C B1CS`. Click the boss for the tactics or the class for the code.

| Boss | Controller | Defeat | Hearts left | Estimated tears |
| --- | --- | ---: | ---: | ---: |
| [Mom's Heart](docs/strategies.md#moms-heart) | [Pilot](src/pilot.hpp) | 4:12.2 | 3 | 652 |
| [Satan](docs/strategies.md#satan) | [SatanPilot](src/satan.hpp) | 4:44.7 | 1 | 736 |
| [Isaac](docs/strategies.md#isaac) | [CathedralPilot](src/isaac.hpp) | 4:55.6 | 1 | 777 |
| [Blue Baby (???)](docs/strategies.md#blue-baby) | [BlueBabyPilot](src/blue-baby.hpp) | 11:01.5 | 1 | 1,831 |
| [The Lamb](docs/strategies.md#the-lamb) | [LambPilot](src/lamb.hpp) | 9:08.0 | 1 | 1,491 |
| [Mega Satan](docs/strategies.md#mega-satan) | [MegaPilot](src/mega-satan.hpp) | 20:55.3 | 1 | 3,352 |

Times use the recording clock at 60 controller frames per second. Blue Baby left ten enemies and four projectiles in play. Isaac kept fighting until 11:14.3. Mega Satan's skull reached zero at 20:55.3 and the ending started at 20:59.7. [Frame counts and damage events](results/wins.csv) distinguish defeat from the end of each encounter.

These are selected wins, not a success rate. Attack order varied even with the same seed. Earlier fights used earlier revisions of the shared planner. The repository contains the latest strategy code and regression tests.

## How it works

Every display frame, the controller receives a snapshot of Isaac, enemies, projectiles and active effects. It predicts movement with inertia, scores candidate paths for collision risk and firing position, then uses only the first input before planning again.

The default search considers nine movement choices over three intervals of 6, 8 and 10 frames. It abandons a path when its accumulated cost already exceeds the best complete route. Boss-specific controllers add tactics such as simulating homing shots separately for each route or predicting the rotation of The Lamb's cross.

- [Boss strategies](docs/strategies.md) explains the six fights, including failure cases.
- [Controller interface](docs/controller.md) describes observation units, input codes and integration.
- [Scenario tests](tests/) exercise individual decisions using small, controlled observations.

## Scope of the release

The original runs used a local adapter to enter each boss room directly, read entity state and send movement and shooting inputs. The game handled damage and collisions. Mega Satan started at full health. Reduced-health practice attempts are excluded from the results.

This repository provides the decision code, an offline demonstration and tests. To play live, supply a game adapter that produces the observations described above. The machine-specific launcher, game files, saves, recordings and soundtrack stay outside the repository.
