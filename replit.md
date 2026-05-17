# Street Dash — Endless Runner

A 3D endless runner game built with Three.js and React, running fully in the browser.

## Run & Operate

- Game runs automatically via the `artifacts/endless-runner: web` workflow
- `pnpm --filter @workspace/endless-runner run typecheck` — type-check the game
- `pnpm --filter @workspace/api-server run dev` — run the API server (port 5000, optional)

## Stack

- pnpm workspaces, Node.js 24, TypeScript 5.9
- Game: Three.js 0.184, React 18, Vite
- UI overlay: React + Tailwind CSS
- No backend required for the game itself

## Where things live

- `artifacts/endless-runner/src/game/` — all game logic (TypeScript)
  - `constants.ts` — tuning numbers (speed, lanes, colors)
  - `Player.ts` — animated character controller, hit detection, power-up state
  - `World.ts` — procedural city world generation (road, buildings, lamp posts, billboards)
  - `Obstacles.ts` — obstacle spawning patterns + coin/power-up pickup system
  - `Particles.ts` — GPU particle system (coin sparks, dust, explosions, speed lines)
  - `Game.ts` — main game loop, camera, input, state machine
- `artifacts/endless-runner/src/pages/GamePage.tsx` — React HUD overlay + menus
- `artifacts/endless-runner/src/App.tsx` — root component

## Architecture decisions

- All game objects live in a single Three.js Scene; scrolling is achieved by moving the player group Z position rather than moving the camera, making obstacle/pickup Z math simpler.
- The particle system uses a single `THREE.Points` object with a pre-allocated Float32Array pool (max 2000 particles) — no per-frame allocations.
- React is used only for the HUD/menu overlay (pointer-events-none div on top of the canvas); the game loop is entirely vanilla Three.js RAF.
- Obstacle and pickup spawn/cull is driven by `scrollZ`, a monotonically increasing value; chunks beyond `scrollZ + 12` are removed.
- Power-ups are timers on the Player object; the Game class reads them each tick for collision/speed modifiers.

## Product

Street Dash is a 3-lane 3D endless runner. The player must dodge and jump over obstacles while collecting coins and power-ups. Features:
- Swipe (mobile) or arrow key / WASD (desktop) controls
- Jump, roll, and lane-switch mechanics
- Procedurally generated cyberpunk city (buildings, neon signs, lamp posts)
- 4 power-ups: Magnet (auto-collect coins), Shield (absorbs one hit), 2× Score Multiplier, Speed Boost
- Particle effects for coin collection, impacts, dust trails, speed lines
- Lives system (3 hearts) + one free revive per run
- Persistent high score via localStorage
- Slow day/night lighting cycle

## User preferences

- Target: web browser game (Three.js), NOT Android APK
- All game code lives in `artifacts/endless-runner/src/game/`

## Gotchas

- WebGL is not available in the Replit screenshot tool (headless browser, no GPU). The game will show "WebGL Not Available" in previews taken by the agent. It works correctly in any real browser.
- The C++ files in `app/src/main/cpp/` are dead code from an earlier misguided approach — they can be deleted safely.
- `setIdlePose()` on Player must remain public (called from Game.tickMenu).
