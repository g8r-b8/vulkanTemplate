# Runbook

Common commands for day-to-day work with this template. See `CLAUDE.md` for conventions, `ROADMAP.md` for what's in/out of scope.

## Build & run

```bash
cmake -S . -B build -G Ninja     # configure (once per fresh clone)
cmake --build build              # incremental
./build/vk_template              # ESC or close window to exit
```

Shaders compile as part of the build via CMake (glslc).

## Docs site (mkdocs)

```bash
# First-time setup (once per fresh clone):
python -m venv .venv-docs
.venv-docs/bin/pip install -r docs/requirements-docs.txt

# Serve locally with live-reload:
.venv-docs/bin/mkdocs serve                          # http://127.0.0.1:8000
.venv-docs/bin/mkdocs serve --dev-addr 0.0.0.0:8000  # also reachable on LAN

# Stop:
pkill -f "mkdocs serve"
```

`mkdocs.yml` changes require a server restart (livereload only catches `.md` edits).

## Performance diagnostics (nvim / system)

Useful when clangd or the editor feels sluggish on this codebase.

```bash
pgrep -laf "nvim|clangd"                                # find stale sessions
kill <pid>                                              # close stale nvim sessions
: > ~/.local/state/nvim/lsp.log                         # truncate bloated LSP log
nvtop                                                   # GPU per-process usage
ps -eo pid,pcpu,pmem,args --sort=-pcpu | head -10       # top CPU hogs
renice -n 19 -p <pid>                                   # background-priority a runaway
```

In nvim:

```
:LspInfo                                                # confirm clangd attached + root_dir
:LspRestart                                             # restart LSP (picks up .clangd changes)
:lua vim.lsp.set_log_level(vim.log.levels.OFF)         # stop LSP file logging
```

## Project structure quick reference

```
src/             — C++ source
shaders/         — GLSL source (compiled to SPV at build time)
build/           — CMake/Ninja output (gitignored)
docs/            — mkdocs site source
assets/          — runtime assets (test texture, etc.)
third_party/     — single-header dependencies (stb_image.h)
.clangd          — clangd config (perf tuning + compile-commands path)
CLAUDE.md        — collaboration conventions, tech stack
ROADMAP.md       — what's in the template + what to add per project
README.md        — public-facing summary
```
