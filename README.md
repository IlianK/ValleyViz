# ValleyViz

A desktop app (Qt Widgets, C++17) that animates numerical optimization: six methods look for the deepest point of a landscape, although each of them only knows the ground where it has been. You can watch them step by step with their pseudocode, compare them on the same landscape, or race against them in the fog.

![Damped Newton following a curved valley, with its pseudocode](docs/images/single-view.png)

## Features

- Six methods on eight landscapes: convex quadratic, ill-conditioned valley, curved valley (Rosenbrock), saddle point, four minima (Himmelblau), plateau, many local minima (Rastrigin) and random terrain
- Play, pause, single step and restart, with adjustable speed
- Pseudocode drawer that follows the method line by line
- Click on the map to start from anywhere
- **Compare all:** every method at once, ranked at the end, with the reason why the others didn't arrive
- **Race them:** a game where you look for the deepest point yourself

## Methods

| Method | Uses | Where it fails |
|---|---|---|
| **Gradient Descent** | slope | jumps from wall to wall in narrow valleys |
| **Momentum** | slope | overshoots, and has trouble with bends |
| **Newton** | slope and curvature | also stops at saddle points and maxima |
| **Damped Newton** | slope and curvature | stops in the first local minimum it finds |
| **Nelder–Mead** | only heights | slow in long valleys, and also stops in local minima |
| **Simulated Annealing** | only heights | sometimes gets out of a local minimum, but needs many steps |

![Compare all on the saddle point landscape: five methods end in the wrong place, Simulated Annealing finds the deepest point](docs/images/compare-all.png)

## The game

**Race them** hides the landscape in fog. You see the ground close to where you have been, an arrow that points straight downhill, and your height above the deepest point. Click where you want to jump, up to 2.5 km away, or aim with the arrow keys and jump with Enter.

Whenever you jump, every method makes one step. Whoever needs the fewest steps wins. If the ground is flat but you are still high up, you are in a local minimum or at a saddle point.

![A race in an ill-conditioned valley, four jumps in](docs/images/game.png)

At the end the fog lifts and you see everyone's route. Point at the chart to see who was where after each step.

## Build and run

Requires CMake and Qt 6 (Widgets), tested with Qt 6.4. The code is also written for Qt 5.15, but not tested with it. On Ubuntu / Pop!_OS:

```bash
sudo apt install cmake g++ qt6-base-dev libqt6svg6
```

```bash
cmake -S . -B build/Release -DCMAKE_BUILD_TYPE=Release
cmake --build build/Release -j
./build/Release/ValleyViz
```

## Tests

```bash
ctest --test-dir build/Release --output-on-failure
```

They check that the goal really is the deepest point of each map, that no method leaves the map, that Damped Newton never goes up, and that each landscape catches the methods it's meant to catch. A second test uses every control of the window, also in random order, to make sure that it doesn't crash.

## How it works

Each landscape in `landscape.cpp` is a formula for the height, turned and changed a bit by a random number. Slope and curvature are measured by comparing the heights of points that are very close together. The methods in `algorithms/` get nothing else. Only the app knows where the deepest point is, because it searches the whole map beforehand.

To add a method, subclass `Optimizer`, return the next place from `next()`, and register it in `algorithms/algorithmregistry.cpp`. For a button in the sidebar, add it to `kGroups` in `mainwindow.cpp`.

## License

ValleyViz is free software, licensed under the
[GNU General Public License v3.0](LICENSE). You may use, change and share it;
if you distribute a program based on it, that program must also be released
under the GPLv3 with its source code.
