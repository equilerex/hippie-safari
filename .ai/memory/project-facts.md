# Project Facts

## Stack

- Framework: Arduino on PlatformIO
- Language: C++
- Package manager: PlatformIO
- Test runner: Unity on the host, `pio test -e native` (`npm test`, `npm run test:watch`)
- Build tool: `pio run -e esp32-a1s-audiokit`
- Main app entry: `src/main.cpp`

## Architecture

Module map, data flow, boot order, constraints and health signals: `_architecture/ARCHITECTURE.md`. Visitor-facing rules: `docs/behavior.md`.

## Hardware

### Board
- AI-Thinker ESP32-A1S Audio Kit V2.2
- ESP32-WROVER module
- Codec: ES8388

### Pins, buses and addresses

`docs/hardware.md` is the only pin map. No GPIO is free: buttons go on a PCF8574, other devices on the external I2C bus (SDA 18, SCL 23).

## Commands verified

- Build: `pio run -e esp32-a1s-audiokit`
- Upload: `pio run -e esp32-a1s-audiokit -t upload`
- Monitor: `pio device monitor -e esp32-a1s-audiokit`
- AST Graph Update: `npm run graph:update` (AST-only, run automatically on pre-commit)
- Serena Memory Sync: `npm run serena:sync` (copies .ai facts to Serena and generates C++ class summaries via Ollama, manual only: too slow to block commits)
- Documentation Mapping: `npm run graph:link` (updates C++ symbol-to-documentation mapping)
- Semantic Enrichment (Local LLM): `npm run graph:enrich` (runs deep semantic extraction using qwen2.5-coder:7b via local Ollama on-demand)
- Semantic Enrichment (32B model): `npm run graph:enrich:32b` (runs deep semantic extraction using qwen2.5-coder:32b via local Ollama on-demand)
