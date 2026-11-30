# Contributing to symusic

Bug reports with a failing file or snippet, fixes and new features are welcome. Discuss changes larger than a small fix in an issue first. Read the [architecture](docs/design/architecture.md) and [shared semantics](conformance/semantics.md) before changing code.

## Set up

Clone with submodules and work inside a virtual environment, never the system Python. The project uses [uv](https://docs.astral.sh/uv/) for environments and tools; plain `pip` inside a venv works too.

```sh
git clone https://github.com/Yikai-Liao/symusic
cd symusic
python3 scripts/update_submodules.py   # pinned submodules, one snapshot each
uv venv -p 3.12 && source .venv/bin/activate
uv pip install ".[test]" -r docs/requirements.txt
uv tool install prek && prek install   # git hooks from prek.toml
```

`scripts/update_submodules.py` checks out each submodule at its pinned commit without history. Run it again after pulling a change to a pin. In a linked worktree it reuses the main checkout's submodule clones that have full history, so those need no download; the worktree then depends on the clones under the main checkout's `.git/modules/` staying in place. [Paseo](https://paseo.sh) runs the script in every new worktree through `worktree.setup` in the committed `paseo.json`.

The hooks format C++ with [clice](https://github.com/clice-io/clice), which must be on `PATH`: download a release, or on Linux x86_64 run `.github/scripts/install_clice.sh` and add the directory it prints to `PATH`.

Use a regular CPython build (3.10+). Free-threaded builds (`3.13t`, `3.14t`) are not supported yet: importing the extension emits a GIL `RuntimeWarning`, which pytest turns into an error. The compiler must support C++20 (GCC 14+, AppleClang 17+ / Clang 15+ on macOS 13+, or MSVC 2022) and CMake 3.21+. On Windows, run from a Visual Studio Developer shell so `pip install .` uses Ninja and MSVC.

## Build

Build and install the extension with pip, not by driving CMake targets by hand:

```sh
pip install . -C cmake.define.CMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF   # fast local iteration
pip install .                                                          # release flags
```

Reinstall after every change to `src/`, `include/`, `bindings/python/`, `assets/`, or `skills/symusic/`. The installed package, not the source tree, is what tests import, so a stale install tests old code. Installing also regenerates `symusic/_core.pyi` from `bindings/python/core_stubgen.pattern`. For profiling with debug symbols, use standard `-C cmake.build-type=RelWithDebInfo`.

Project CMake settings use the `SYMUSIC_` prefix:

| Option | Default | Purpose |
|---|---|---|
| `SYMUSIC_BUILD_PYTHON` | OFF (ON through pip) | nanobind extension (`_core`) and generated `_core.pyi` stub |
| `SYMUSIC_BUILD_TESTS` | OFF | Catch2 suite, C99 ABI test, header audit and 4 CMake consumer tests |
| `SYMUSIC_BUILD_EXAMPLES` | OFF | C++ examples under `examples/cpp/` |
| `SYMUSIC_BUILD_BENCHMARKS` | OFF | C++ nanobench targets |
| `SYMUSIC_INSTALL` | ON when top-level | Install static `symusic::symusic`, public headers and `symusicConfig.cmake` |
| `SYMUSIC_PYTHON_STUB` | empty | Pre-generated `_core.pyi` from the same revision, required for cross builds |

Standard CMake presets live in `CMakePresets.json`: `dev`, `debug`, `asan-ubsan`, `coverage`, `release`, and `wasm`.

## Validate

Run the checks for every area you touched:

| Change | Checks |
|---|---|
| Core (`include/`, `src/`) | `cmake --preset dev && cmake --build --preset dev -j && ctest --preset dev --output-on-failure` and `asan-ubsan`, then reinstall and run `pytest -n auto tests` |
| Binding or package (`bindings/python/`, `assets/`) | Reinstall, then `pytest -n auto tests` |
| Typing or stubs | Reinstall, then `pytest tests/typecheck` |
| Optional companions (`packages/*`) | Companion C++ tests + isolated venv `pytest` |
| Documentation | `python -m sphinx -W --keep-going -b html docs docs/_build/html`, then `python -m sphinx -W --keep-going -b linkcheck docs docs/_build/linkcheck` |
| Formatting and lint | `prek run --all-files` |
| CI workflows or scripts | `pytest .github/scripts`; see [CI](docs/development/ci.md) |

C++ tests run via `CMakePresets.json` (`dev` includes Catch2 unit tests, strict C99 `c_score_abi.h` check, stdlib-only public-header audit, and 4 CMake consumer smoke tests):

```sh
cmake --preset dev && cmake --build --preset dev -j && ctest --preset dev --output-on-failure
cmake --preset asan-ubsan && cmake --build --preset asan-ubsan -j && ctest --preset asan-ubsan --output-on-failure
```

`clice lint` runs clang-tidy (checks in `.clang-tidy`) using `compile_commands.json` written by `cmake --preset dev` or `debug`. It is not yet a CI gate; do not add findings in code you touch. Report which commands you ran and what you left to CI.

### Benchmarks

symusic has no performance targets and keeps no benchmark history. `benchmarks/` holds a small on-demand A/B check that shows a change did not slow the hot paths down:

```sh
python benchmarks/scenarios.py                    # time the installed package
python benchmarks/ab.py --local                   # same, through the runner
python benchmarks/ab.py origin/main HEAD          # build both refs in Release mode and compare
```

`ab.py` checks each ref out under `--workdir` (default `~/.cache/symusic-bench`, always outside the source tree), builds it in its own virtual environment and alternates the scenarios between the two builds. Pull requests that touch hot paths in `src/` or `include/` (time conversion, parsing, dumping, sorting, container operations) attach the A/B table to the description.

### Tests

Test public behavior, the [shared semantics](conformance/semantics.md), historical bugs and malformed input. Prefer one round-trip test plus focused boundary cases over repeating the same assertion at every layer. Cover all three time units (`Tick`, `Quarter`, `Second`) when behavior depends on the unit. A test without assertions is not a test; do not commit placeholders. Regression files go in `tests/testcases/`, named after the issue they reproduce.

Keep test function names short: use `test_<subject>_<case>` and let the test file supply context. Put input variants in parametrization and state expected behavior in assertions.

### Code and comments

Formatters own style: clice with `.clang-format` for C++, Ruff (configured in `pyproject.toml`) for Python. `.git-blame-ignore-revs` lists the bulk formatting commits; run `git config blame.ignoreRevsFile .git-blame-ignore-revs` once. Names, types, errors, macros, comments and binding patterns follow the [code conventions](docs/development/conventions.md). Write code, comments and logs in English; documentation may be in English or Chinese.

### Dependencies

C++ dependencies are submodules under `3rdparty/`, pinned to release tags or reviewed commits; never track a branch head. The pure-MIT C++ core links `fmt::fmt-header-only` and `minimidi::minimidi` privately and never exposes third-party headers in `include/symusic/`. `pyvec`, `nanobind` and `zpp_bits` live strictly inside `bindings/python/`. Optional non-MIT companions (`packages/symusic-fluidsynth/`, `packages/symusic-abc/`) stay independently packaged outside the base pure-MIT wheel and sdist.

Python runtime dependencies are kept minimal (`numpy`, `click`, `platformdirs`). Optional workflows go in extras (`symusic[fluidsynth]`, `symusic[abc]`, `symusic[all]`), not runtime dependencies.

## Documentation

| Content | Location |
|---|---|
| Agent instructions | [`AGENTS.md`](https://github.com/Yikai-Liao/symusic/blob/main/AGENTS.md) |
| Contribution procedure | This file |
| Shared behavioral contract | [`conformance/semantics.md`](conformance/semantics.md) |
| Design and contracts | [`docs/design/`](docs/design/architecture.md) |
| Code conventions | [`docs/development/conventions.md`](docs/development/conventions.md) |
| User guide and agent skill | [`skills/symusic/`](https://github.com/Yikai-Liao/symusic/tree/main/skills/symusic); the website reads the pages through the `docs/guide` symlink |
| Website | `docs/` (Sphinx + MyST, published on [Read the Docs](https://symusic.readthedocs.io/)) |
| Python API reference | Docstrings at the binding site in `bindings/python/src/`; they reach users through generated `symusic/_core.pyi` and `symusic/__init__.pyi` |
| Planned work and accepted debt | [`ROADMAP.md`](ROADMAP.md) |

The guide pages are read three ways: as the agent skill, on GitHub and on the website. Write them in CommonMark with GitHub tables, and link only to other pages in `skills/symusic/` or to absolute URLs; a relative link that leaves the directory resolves differently through the `docs/guide` symlink. Sphinx and MyST syntax (directives, roles, `(label)=` targets, `toctree`, `include`) belongs only in the website's own pages under `docs/`, because agents and GitHub show it as raw text. `tests/test_docs_examples.py` rejects Sphinx/MyST syntax in `skills/symusic/`, checks every relative link, and runs each page's Python blocks in order as one script. Mark blocks requiring optional extras or network with a `<!-- docs-test: skip, <reason> -->` line above them.

Edit the existing page that owns a topic before adding a new one. Delete obsolete instructions instead of marking them legacy; Git history keeps superseded decisions, so do not add separate decision records or dated reports. New Markdown paragraphs occupy one line. The website includes this file and `ROADMAP.md` directly; edit their root sources.

## Commits and pull requests

Titles follow [Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/): `type(scope): summary`, imperative, lowercase, no final period, at most 72 characters.

| Type | Change |
|---|---|
| `feat` | New public API or capability |
| `fix` | Incorrect behavior |
| `perf` | Measured performance change |
| `refactor` | Structure without behavior change |
| `docs` | Documentation, docstrings or comments |
| `test` | Tests only |
| `ci` | Workflows or CI scripts |
| `build` | Build system, packaging or dependencies |
| `style` | Formatting only |
| `chore`, `revert` | Other maintenance or a revert |

Optional scopes: `core`, `io`, `abc`, `abi`, `binding`, `python`, `cli`, `cmake`, `typing`, `synth`, `pianoroll`, `docs`, `deps`, `ci`. Keep behavior changes, refactors and performance changes in separate pull requests. Describe user-visible changes in the pull request; release notes are written from merged pull requests.

## AI-assisted contributions

AI assistance is welcome, and a person stays accountable for the whole change. Read and understand every line you submit, run the checks above rather than predicting their results, and disclose the tools you used in the pull request. Coding agents follow [`AGENTS.md`](https://github.com/Yikai-Liao/symusic/blob/main/AGENTS.md).

## Releasing

1. Set `version` in `pyproject.toml`, `project(symusic VERSION ...)` in `CMakeLists.txt`, and `__version__` in `bindings/python/python/symusic/__init__.py`.
2. Run **CI** manually with `compatibility` enabled and run **Wheels** on that commit; wait for both to pass. Daily PR checks use Linux plus one Windows Python job, and only packaging changes build a smoke wheel.
3. Publish a GitHub release with a `vX.Y.Z` tag and notes generated from merged pull requests. Publishing runs `.github/workflows/release.yml`, which builds the wheels and the sdist again and uploads them to PyPI.
