# Repository Guidelines

## Project Structure & Module Organization

- `vibeye_agent/` contains the Python service. `sources.py` reads agent data; `normalize.py` maps events to statuses; `daemon.py` coordinates polling; `mqtt_out.py` publishes snapshots; `web.py` serves the debug API/page.
- `scripts/agent_hook.py` and `install_hooks.sh` integrate hooks. Configuration examples live in `config.example.json`; operational and protocol details are in `docs/`, `hooks.md`, and `DISPLAY_PROTOCOL.md`.
- `tests/` contains pytest tests for hooks, normalization, and file-based sources.
- `hardware/` is the PlatformIO ESP32-C3/ST7789 client (`src/`, `include/`, and `platformio.ini`).

## Build, Test, and Development Commands

```bash
python3 -m pip install -r requirements.txt       # install runtime dependencies
python3 -m pytest                                 # run the Python test suite
python3 -m vibeye_agent --config config.example.json --dry-run --once
                                                   # collect once without MQTT
python3 -m vibeye_agent --config config.example.json
                                                   # run the monitor continuously
./install_hooks.sh                                 # install Codex/Claude hooks
cd hardware && pio run                             # build firmware
cd hardware && pio run -t upload                   # flash the connected board
```

Use a copied local configuration for development. The debug server defaults to `127.0.0.1:8765`; `/healthz` is suitable for smoke checks.

## Coding Style & Naming Conventions

Follow the existing Python style: four-space indentation, small functions, `snake_case` for functions/variables, `PascalCase` for classes, and uppercase names for constants. Prefer dataclasses and type hints when extending the model. Keep JSON keys and MQTT topics backward-compatible. C++ changes should match the surrounding Arduino style and keep board-specific pins in `include/board_pins.h` or build flags. No formatter or linter is configured; avoid unrelated reformatting.

## Testing Guidelines

Add focused pytest cases under `tests/` with filenames `test_*.py` and functions named `test_*`. Use `tmp_path` for filesystem fixtures; do not read real home-directory session data. Run `python3 -m pytest` before submitting. No coverage threshold is enforced; cover new parsing, normalization, and hook behavior, including malformed or missing input.

## Commit & Pull Request Guidelines

Use short Conventional Commit subjects, matching history: `feat:`, `fix:`, `docs:`, or `chore:` plus an imperative summary (for example, `fix: handle missing session metadata`). Keep commits focused. Pull requests should describe behavior/configuration changes, link issues, list test/build commands, and attach screenshots or serial output for UI or hardware changes. Call out MQTT schema, topic, or compatibility impacts.

## Security & Configuration Tips

Never commit real broker credentials, tokens, session data, or `config.json`; use `config.example.json` and keep secrets in ignored files such as `hardware/include/secrets.h`. Avoid public MQTT brokers for sensitive data; use TLS, authentication, and ACLs in production.
