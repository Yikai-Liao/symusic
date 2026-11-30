# Instructions for coding agents

symusic is a pure-MIT C++20 symbolic-music library (MIDI, piano rolls, WAV output, frozen `v1` C99 score ABI) with a nanobind Python binding and optional companion packages (`packages/symusic-fluidsynth`, `packages/symusic-abc`). Keep code, comments and logs in English; documentation may be in English or Chinese.

## Read only for your task

Batch the reads for your task in one step. Each link points to a section; read the section, not the whole file, and follow deeper links only when the task needs them.

| Task | Read first |
|---|---|
| Understand the code layout or plan a refactor | [Architecture](docs/design/architecture.md) |
| Write or change C++, binding or Python code | [Code conventions](docs/development/conventions.md) |
| Check shared behavioral rules across bindings | [Shared semantics](conformance/semantics.md) |
| Add a feature or change behavior | [Adding a feature](docs/design/architecture.md#adding-a-feature), [contracts](docs/design/architecture.md#contracts), [validation](CONTRIBUTING.md#validate) |
| Fix a bug | [Contracts](docs/design/architecture.md#contracts), [tests](CONTRIBUTING.md#tests) |
| Change bindings, typing or stubs | [Python typing](docs/design/architecture.md#python-typing), [build](CONTRIBUTING.md#build) |
| Change MIDI, ABC or pickle I/O | [Data flow](docs/design/architecture.md#data-flow) |
| Add or update a dependency | [Dependencies](CONTRIBUTING.md#dependencies) |
| Edit documentation or docstrings | [Documentation](CONTRIBUTING.md#documentation) |
| Work on known debt or plan work | [Roadmap](ROADMAP.md) |
| Change CI, or add a top-level file or directory | [CI](docs/development/ci.md) |
| Commit, open a PR or release | [Commits and pull requests](CONTRIBUTING.md#commits-and-pull-requests), [releasing](CONTRIBUTING.md#releasing) |

The [documentation index](docs/README.md) covers user-facing topics.

## Commands

Run from the repository root inside a virtual environment:

```sh
python3 scripts/update_submodules.py                  # per clone or worktree, and after a pin changes
uv pip install ".[test]" --config-settings-package symusic:cmake.define.CMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF
pytest -n auto tests
cmake --preset dev && cmake --build --preset dev -j && ctest --preset dev --output-on-failure
cmake --preset asan-ubsan && cmake --build --preset asan-ubsan -j && ctest --preset asan-ubsan --output-on-failure
prek run --all-files                                   # needs clice on PATH
```

- Reinstall after any change to `src/`, `include/`, `bindings/python/`, `assets/`, or `skills/symusic/`; tests import the installed package, its generated `symusic/_core.pyi`, and its bundled skill directory.
- Use a regular CPython. Free-threaded builds (`3.13t`, `3.14t`) emit a GIL `RuntimeWarning` that pytest turns into an error; `uv venv` may pick one by default, so pass `-p 3.12`.
- Keep ad-hoc build directories outside the source tree; `build/` (used by `CMakePresets.json` and `clice lint`) is Git-ignored.

## Always preserve

- The [shared semantics](conformance/semantics.md) and [contracts](docs/design/architecture.md#contracts): the same semantics for `Tick`, `Quarter` and `Second`; stable Python references via `pyvec v0.2`; stdlib-only public C++20 headers under `include/symusic/`; frozen `v1` `c_score_abi.h`; MIDI and `SYMZ v2` pickle round trips; explicit errors on invalid input.
- Algorithms live in the C++ core (`include/symusic/`, `src/*_impl.h`). `bindings/python/` adapts types over `pyvec::PyVec` and never leaks `pyvec` into the core.
- Docstrings live at the binding site in `bindings/python/src/`. Reinstall to regenerate `symusic/_core.pyi` via `bindings/python/core_stubgen.pattern`; never edit generated `_core.pyi`.
- Never edit `3rdparty/` submodules in place. Update the pinned commit, or fix upstream.
- Comments explain invariants, units and ownership, not editing history. Delete dead code instead of commenting it out.
- Each fact lives in one document. Update the owning topic when behavior changes, delete obsolete text, and do not add dated reports or decision records. Planned work and accepted debt go to the [roadmap](ROADMAP.md).
- Commit titles follow [Conventional Commits](CONTRIBUTING.md#commits-and-pull-requests). Keep behavior changes, refactors and performance changes in separate commits.

Report the commands you ran, what passed, and what you did not verify.
