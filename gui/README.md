# RSANS desktop app

The desktop GUI for the RSANS engine, built with Tauri 2 (Rust), SvelteKit, TypeScript and Tailwind CSS.

## Setup
Requires Node.js, Rust and [Tauri's system dependencies](https://v2.tauri.app/start/prerequisites/).

```sh
npm install
```

The app runs the engine, `rsans-engine`, as a sidecar, so build the engine first from the repository root (see the main readme):
```sh
cmake -S engine -B engine/build && cmake --build engine/build
```
Building the app copies `engine/build/src/rsans-engine` into `src-tauri/binaries/`, where Tauri bundles it from. Set `RSANS_ENGINE` to use another `rsans-engine` binary. In a plain browser (`npm run dev` without Tauri) there's no engine, so runs are simulated.

## Commands
Run these from this folder:

| Command | Purpose |
|---|---|
| `npm run tauri dev` | Run the app with hot reload |
| `npm run tauri build` | Build a release binary and installers |
| `npm run check` | Type-check the frontend |
| `npm test` | Run the frontend's unit tests (Vitest); `npm run test:watch` reruns them on changes |

## Layout
- `src/`: the SvelteKit frontend, built as a static single-page app
- `src-tauri/`: the Rust backend and Tauri configuration
