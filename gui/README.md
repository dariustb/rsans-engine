# RSANS desktop app

The desktop GUI for the RSANS engine, built with Tauri 2 (Rust), SvelteKit, TypeScript and Tailwind CSS.

## Setup
Requires Node.js, Rust and [Tauri's system dependencies](https://v2.tauri.app/start/prerequisites/).

```sh
npm install
```

## Commands
Run these from this folder:

| Command | Purpose |
|---|---|
| `npm run tauri dev` | Run the app with hot reload |
| `npm run tauri build` | Build a release binary and installers |
| `npm run check` | Type-check the frontend |

## Layout
- `src/`: the SvelteKit frontend, built as a static single-page app
- `src-tauri/`: the Rust backend and Tauri configuration
