# Tri-Repo Module Boundaries

Clear ownership boundaries across **`minimidi`**, **`pyvec`**, and **`symusic`** eliminate header leaks, reference cycles, duplicated policy, and license entanglement across all language bindings.

## 1. `minimidi` — Standalone SMF Wire Library

**Conclusion:** Ship and freeze **`minimidi v0.10`** for **0.7** as **one single zero-dependency C++20 stdlib header (`<minimidi/minimidi.hpp>`)** — dropping `ankerl::svector` (`SmallBytes`) and every third-party vendor completely, unified around **one single `Event` model** shared by both zero-alloc streaming views (`SmfView`/`TrackView` + scoped `SmfWriter`) and the arena-backed owning `MidiFile` DOM + raw byte replay. `symusic` links both `minimidi` and `{fmt}` **`PRIVATE`** (once MIDI wire parsing and string formatting move into `.cpp` translation units and storage-generic `*_impl.h` headers move into repo-private `src/`), leaving zero third-party or vendor headers in the installed `include/symusic/` tree.

- **One unified event model (`Event`):** Both streaming `TrackView` and owning `MidiTrack` yield the exact same `Event { std::uint64_t tick; EventBody body; }` where `EventBody = std::variant<ChannelMessage, MetaView, SysExView>`. `ChannelMessage` composes `std::uint8_t channel` once with a 7-branch `ChannelBody` (`NoteOff`, `NoteOn`, `PolyPressure`, `ControlChange`, `ProgramChange`, `ChannelPressure`, `PitchBend` — **4 bytes total**, trivially copyable, zero heap allocations; only `PitchBend` exposes symmetric `value()`/`from_value()`, and `NoteOn::is_note_off()` / `ChannelMessage::is_note_off()` handle zero-velocity note-offs). Variable-length `MetaView` (`type` + zero-copy `ByteSpan data`, solving the wire gap where the VLQ length separates `meta_type` from `meta_data`) and `SysExView` (`kind` + zero-copy `ByteSpan data`) expose symmetric decoders (`tempo_mspq()`, `time_signature()`, `key_signature()`, `text()`).
- **Streaming views & scoped writer (`SmfView` / `TrackView` / `SmfWriter`):** `SmfView::parse(ByteSpan)` validates the SMF header in O(1) with zero heap allocations (`smf.header` is immediately readable with zero callback boilerplate). `smf.tracks()` yields lightweight `TrackView` chunk slices (supporting O(1) track skipping and parallel per-track parsing), and `track.for_each(fn)` streams `Event`s into a single lambda (keeping cursor state in CPU registers, stopping early when `fn` returns `false`, and returning `eot_delta` directly — retiring the 4-callback `SmfVisitor` and `Control` enum). Parsing takes no options and never mutates its read-only input (`>127` data bytes preserved verbatim); `symusic`'s `Score` builder applies `MidiReadOptions::strict`. `SmfWriter::write_track([&](TrackWriter& w) { ... }, eot_delta)` owns the complete track lifecycle (auto-emitting EOT, backfilling chunk length, and atomically rolling back on throw) and accepts `ChannelMessage` / `MetaView` / `SysExView` plus zero-allocation typed Meta writers (`write_tempo`, `write_time_signature`, `write_key_signature`, `write_text`), keeping every SMF wire encoding rule and limit check in one authority (`write_file()` handles short writes).
- **Owning lossless DOM (`MidiFile` / `MidiTrack`):** Built directly on top of `SmfView`/`TrackView` in the same header without duplicating a second `Message`/`MetaMessage`/`SysExMessage` hierarchy. Inside `MidiTrack`, every event is stored as a **24-byte trivially copyable, trivially destructible** internal record (`std::uint64_t tick` + `std::variant<ChannelMessage, MetaRef, SysExRef>`, zero raw `union`), while variable-length Meta/SysEx payloads append into one contiguous `bytes_` arena per track (zero per-message `malloc`, zero destructor loop, 25% smaller than 32-byte nodes, sorting never invalidates offsets). Iterating or indexing `MidiTrack` yields the **exact same `Event`** as `TrackView` (`MetaView`/`SysExView` spans borrow from the track's arena while the track is not mutated), holds a single time authority `tick` (deltas computed O(1) on write, never stale), replaces legacy `reinterpret_cast` `cast<NoteOn>()` UB, and pairs checked `to_bytes()` / `write_file()` with separate lossless byte-replay `to_bytes_raw()` / `write_file_raw()`.
- **Explicit round-trip boundary & binding ownership:** `minimidi` preserves SMF wire messages faithfully; `symusic::Score` normalizes note-level musical performance. `minimidi` intentionally keeps plain `std::vector` storage (no `StoragePolicy` / `pyvec` template parameter, because arena-backed `MidiTrack` yields immutable `Event` values rather than mutable `Event&` handles); any standalone Python `minimidi` binding (`pip install minimidi`) lives in `minimidi/bindings/python/` (zero dependency on `symusic`), while an optional post-0.7 `symusic.midi` wrapper lives in `symusic/bindings/python/` (never an extra `packages/` split).

The `minimidi` contract covers MIDI 1.0 Standard MIDI Files only; MIDI 2.0 UMP, if added, gets its own types.

| Area | Contract |
|---|---|
| Input | One complete, read-only byte span. Streaming reads allocate nothing on success; building an error may allocate. |
| Header | Formats 0, 1 and 2. The division is a sum type: ticks per quarter, or SMPTE frames per second with ticks per frame. Header bytes beyond the six defined ones are skipped. `SmfView::parse(bytes)` parses the header in O(1) without scanning tracks. |
| Time | Each `Event` carries its monotonic `std::uint64_t tick` (accumulated from raw deltas; any caller needing raw delta computes `ev.tick - prev_tick` losslessly). A delta VLQ longer than four bytes is an error. |
| Pull & `for_each` | `for (TrackView track : smf.tracks())` yields `MTrk` slices lazily (skipping unknown chunks by declared length); `track.for_each(fn)` invokes `fn(const Event&)` in file order, stops immediately if `fn` returns `false`, propagates exceptions unchanged, and returns `eot_delta`. |
| Lifetime | During `track.for_each(fn)`, `MetaView::data` and `SysExView::data` point directly into the caller's read-only input buffer (never a temporary decode buffer); `ChannelMessage` (4 B) is passed by value. On `MidiTrack`, `Event` spans borrow from the track's `bytes_` arena until the track is mutated or destroyed. |
| Errors | A structural error stops reading with `ParseError` carrying file-wide `byte_offset`, `track_index`, and `event_index`: a chunk or length that runs past the input, a data byte where a status byte is needed with no status to reuse, or an over-long VLQ. Data bytes above 127 are delivered as written only inside correctly framed channel messages; `SmfView` does not recover broken files. |
| Classification | Mutually exclusive sum types: `ChannelMessage` (4 B, `channel` + 7-branch `ChannelBody`), `MetaView` (explicit `type` + `data`), and `SysExView` (explicit `kind` + `data`). Only `ChannelMessage` carries a channel (`std::uint8_t`, never `optional`); only `PitchBend` exposes `value()`. |
| SMF details | The end-of-track delta counts toward the track's length and is returned by `track.for_each()`; bytes after end of track in its chunk are skipped. Unknown chunks are skipped by their declared length. `F0` and `F7` events both carry a VLQ length, and an `F7` escape or continuation packet is delivered as its bytes. Running status reuses the last channel status, also across meta and SysEx events: the specification says those cancel it, files in the wild rely on it anyway, and no compliant file reads differently. |
| Writer | `SmfWriter::write_track(fn, eot_delta)` builds each track in memory, automatically writes `EndOfTrack`, and backfills the `MTrk` chunk length on scope exit (atomically rolling back the partial track if `fn` throws), so the sink never needs to seek and callers cannot forget `end_track()` or nest tracks. Every value is checked before it is written (data bytes `<= 127`, `tpq` in `1..32767`, `mspq <= 16777215`, deltas below `2^28`); a failed check throws and discards the partial output. Writing the finished buffer to a file handles short writes. |
| Fidelity | Three levels, each named separately. **Message semantics** is the `Score` round trip of [MIDI export](./semantics.md#midi-export). **Raw payload** is what streaming `TrackView` gives: each event's bytes as written. **Byte replay** writes a `MidiFile`'s held tracks back unchanged, invalid data bytes included (`MidiFile::to_bytes_raw()` / `write_file_raw()`), kept separate from the checked writer (`to_bytes()` / `write_file()`) so the checked writer's promise stays unconditional. |

The symusic adapter, not minimidi, owns the musical policy: note pairing, track grouping, the `i32` time limit, SMPTE rejection and reading a format 2 file's sequences onto one timeline, as for format 1 ([MIDI import](./semantics.md#midi-import)).
- **Wire-safety bugs fixed in `minimidi`:** buffer over-reads, `reinterpret_cast` type-punning UB, SMPTE union UB, EOT delta loss, `0xF7` continuation SysEx handling, `Message::channel()` on `0xFF` Meta events, and banning `std::ios_base::failure`.

## 2. NoteOn / NoteOff Pairing (`midi_notes.h`) — Keep in `symusic`

**Conclusion:** Keep note pairing in `symusic`; move **only** the stateless MIDI 1.0 spec predicate `NoteOn::is_note_off()` / `ChannelMessage::is_note_off()` (`NoteOff` or `NoteOn` with `velocity == 0`) to `minimidi`.

| Concern | Owner | Why |
|---|---|---|
| Raw MIDI messages & `ChannelMessage::is_note_off()` | `minimidi` | MIDI 1.0 wire protocol defines only instant messages, never duration notes |
| FIFO pairing, hanging-note policy, channel/program/drum grouping ([MIDI import](./semantics.md#midi-import)), `i32` overflow, CC64 sustain tracking | `symusic` | Performance-modeling policy tightly coupled to `ScoreBuilder` |

## 3. `pyvec v0.2` — Zero-Cycle Binding Vector for Python

**Conclusion:** Keep the `pyvec` name (`3rdparty/pyvec`, rewritten as **`pyvec v0.2`**) and isolate it inside `bindings/python/`, the one binding that needs both C++-backed full-core performance and stable per-element references under deterministic CPython reference counting. C++ Core and the C99 ABI use plain `ValueStorage` (`std::vector`). Meanwhile, **Go (`bindings/go`)** and **JS/TS (`bindings/js`)** each keep `Score`, `Track`, and events natively in their host language—Go with native value structs and contiguous `[]Note` slices (since Go has no `[]` overloading and high per-call `cgo` cost), and JS/TS with native TypeScript classes and JS arrays (since JS `Array.push` is strictly pass-by-reference for objects, `FinalizationRegistry` runs unpredictably, and even under WebAssembly 3.0 GC a C++20 core still runs in linear memory without finalizers to release `shared_ptr` refcounts). Both Go and JS/TS implement straightforward `Score`/`Track` operations directly (verified against the shared `conformance/` suite) and cross into the C++ `ValueStorage` core (`cgo` / N-API / WASM) strictly for MIDI wire I/O (`minimidi`) and FluidSynth `Synthesizer` (the one handle requiring `Close()` / `dispose()`), passing event lists in bulk via `EventColumns` ([JS and CLI](./js-cli.md)).

- **Monotonic 3-state architecture:** `Flat` → `PagedDirect` (`kCap = 256` bitshift indexing) → `PagedIndirect`, **never implicitly demoting**, so a handle taken in one mode is not invalidated by a later mode change. This removes one class of use-after-free; free-threaded Python still needs per-container locking for concurrent mutation.
- **Zero strong reference cycles:** Leaf 4KB-class `AlignedPage` blocks never hold external references. External `shared_ptr<T>` pushes live in a list-owned `ext_owners_` vector + freelist referenced via a **Tagged Pointer (`bit 0 = 1`)** (`max(alignof(T), 2)` slot stride supports `alignof(T) == 1`). Passes self-reinsert (`a.push_back_shared(a.share(0))`) and cross-list (`a <-> b`) zero-leak ASan/UBSan tests, and releases deleted external objects immediately.
- **O(1) `is_flat()` / `flat_data()` & zero-copy CoW `try_share_flat()`:** Returns non-null **only** in `Mode::Flat` — zero false positives after `reverse`, `sort`, `del`, or `[::2]`. `Flat` storage carries an atomic `export_pins` counter: `try_share_flat()` returns a move-only, zero-allocation `FlatPin` (`relaxed` increment; destructor runs `fetch_sub(1, memory_order_release)` with no GIL), and every non-`const` access or `share()`/`share_begin()` upgrade checks `export_pins.load(memory_order_acquire) != 0` and detaches via Copy-on-Write (CoW) first—keeping exported `SymusicCScore` buffers 100% immutable without dangling pointers or ARM64 data races. `share(i)` is non-`const`, so concurrent reads through a `const PyVec` are safe while no thread mutates it.
- **Source-level anti-fragmentation & clean C++20 STL API:** Finalized companion `pyvec::make_pinned<T>(Args&&...)` (`[[nodiscard]] std::shared_ptr<T>`) thread-local 4KB page pool for standalone Python `Note(...)` allocations. Single zero-dependency header `<pyvec/pyvec.hpp>` (`namespace pyvec`, class `PyVec<T>`, replacing legacy `pycontainer::pyvec`) drops Python-specific spellings and negative-index `pypos` (`append`/`getitem`/`pypos`) and bundled `timsort` (`if (std::is_sorted) return; std::stable_sort(...)`; skip premature `sort_with` hook in `v0.2`), while exposing full C++-normalized bulk, slice, and storage-policy primitives: `extend` / `extend_shared` (including `std::span<const handle_type>`), `Slice{start, count, step}` (`slice_shared` / `replace_slice_shared` / `erase_slice`, single-pass O(N) and self-alias safe), `permute(std::span<const std::size_t>)` (backing single-pass Schwartzian Python `sort(key=...)` while preserving handle identity), `erase_if(Pred)`, `emplace_back`, `set_shared`, `pop`, `front`/`back`, `reserve`, `swap`, and named `iterator` / `const_iterator` / `shared_iterator` (`begin`/`end`, `cbegin`/`cend`, `share_begin`/`share_end`).
- **Why no `contiguous()` in Python's public API:** In-place compaction would silently sever live external `Note` references, while conditional-copy creates unpredictable aliasing on mutable containers and leaks binding storage internals. Instead, deep copies (`score.copy()`, `copy.deepcopy`) build fresh storage, flat unless the copied graph shares an element: within one list (`[n, n]`) or across lists, when two copied lists hold the same note. Bulk callers construct via `EventList.from_numpy(...)`.

### Contract for `pyvec v0.2`

The three modes, the 256-slot pages, the tagged pointer and the page pool are implementation choices; they may change while the performance budget and these rules hold.

| Operation | Contract |
|---|---|
| Insert a value | Creates an independent element. |
| `push_back_shared(h)` | Inserts the element that `h` owns. One element may sit in several slots and lists; removing one slot leaves the others. |
| Copy constructor | Deep: copies every element, as `std::vector` does. Python's shallow copy uses a separately named share path. |
| `share(i)` | Returns an owning `std::shared_ptr<T>` to element `i`; out of range throws `std::out_of_range`. The first call may move the list out of flat mode; a throw leaves the list unchanged. |
| `[]`, `at`, iterators | Return `T&` borrows, valid until the list's next structural change. A handle stays valid until its last owner drops it. |
| `extend` / `extend_shared` & `slice_shared` / `replace_slice_shared` / `erase_slice` | `Slice{start, count, step}` takes caller-normalized bounds (`step != 0`). Bulk value `extend` preserves `Flat` mode; `extend_shared` and `replace_slice_shared` share handles safely even on self-aliasing (`a.extend_shared(a)`, `a[:] = a`); `erase_slice` compacts in a single O(N) pass; `slice_shared` retains only the 4KB pages holding the sliced elements. |
| `permute` & `erase_if` | `permute(order)` validates the index permutation and reorders slot handles in one atomic commit (backing Python `sort(key=...)` single-pass key evaluation without breaking handle identity); `erase_if(pred)` compacts matching slots in one O(N) pass, satisfying `StoragePolicy`. |
| `sort`, `reverse`, `insert`, `erase` | The list's members move element handles, so a handle keeps meaning the same note. Generic algorithms that swap through `T&`, such as `std::sort(v.begin(), v.end())`, exchange values instead and do not keep identity. |
| `flat_data()` & `try_share_flat()` | `flat_data()` is non-null only in flat mode (non-`const` overload triggers CoW detach if pinned). `try_share_flat()` returns an O(1) zero-allocation `FlatPin` in flat mode (`export_pins` `acquire`/`release` CoW); empty in paged/mixed modes. |
| Removal and destruction | A removed element lives while a handle owns it and is destroyed exactly once, when its last owner goes. The page pool never reuses a live slot. |
| Cycles | The library's own structures hold no strong cycle. An element type that owns handles to its own list can still form one. |
| Threads | Concurrent reads of a list that no thread mutates are safe, and a page may be freed on another thread. A `const` list does not make shared elements read-only: another alias can still change them. |
| Allocation failure | Mode upgrades and owner registration commit after their allocations succeed, so `std::bad_alloc` leaves the list and every owner unchanged. |

### Prototype Benchmarks (`-O3`; the prototype also passes ASan/UBSan)

| Workload | `pyvec v0.2` Result | Baseline Comparison |
|---|---|---|
| Bulk 200k `Note` (`adopt` + RAM) | **12.0 B/el**, `adopt` **0.02 µs** | Matches `std::vector`; **40% less RAM** vs `pyvec 0.6` (20 B/el) |
| 1-element slice retention | **4.1 KB** retained | vs **2.4 MB** (**580× reduction**) |
| External 10k `shared_ptr` append + 200k scan / random / `PagedDirect` | Append **44.9 µs**, scan **241.6 µs**, random **1,664 µs**, `kCap=256` **262.2 µs** | **8.4× faster** than ExtTable hash (379.1 µs); **1.69× faster** scan (409.1 µs); **1.40× faster** random (2,336 µs); **1.25× faster** bitshift vs `kCap=339` div/mod (326.9 µs) |
| Sort 200k (`is_sorted` + `std::stable_sort`) | Random **11.11 ms**, sorted **0.225 ms** | **25% less time** on random (14.86 ms) and **15% less time** on sorted (0.265 ms) than `gfx::timsort` |

## 4. Pure-MIT Audio Base & Separately Packaged `packages/` (`symusic-fluidsynth`, `symusic-prestosynth`, `symusic-abc`)

**Conclusion:** Keep core `symusic` **100% pure MIT** (zero GPL, zero LGPL, zero `dlopen`, zero `Threads`, zero `libcurl`/TLS) with shared zero-dependency `AudioBuffer` / `to_wav()` / `write_wav()` / `RenderOptions`, `assets/soundfonts.json` + `download_soundfont()`, and Python's lightweight `symusic.Synthesizer` `Protocol`. Isolate synthesizer backends and ABC into independently packaged subfolders under **`packages/`** (each carrying its own `LICENSE`, `pyproject.toml`, `CMakeLists.txt`, and pre-1.0 versioning **outside core `symusic`'s 0.7 stability promise**), all interchanging with core `symusic` through `c_score_abi.h` (`Score.from_c_score()` / `__symusic_c_score__()`) or MIDI bytes.

> [!NOTE]
> **License & stability boundary note**
>
> Excluding `packages/**`, `3rdparty/abcmidi/**`, and `3rdparty/prestosynth/**` from root `sdist.exclude` and root `CMakeLists.txt` leaves **every** core `symusic` distribution (C++ `find_package`, default ~1–2 MB Python wheel, npm/WASM, Go, CLI) **100% pure MIT**—no GPL, no LGPL, no `dlopen`, and no `Threads` required. Companion packages under `packages/` evolve independently and are **not** covered by core `symusic`'s `0.7 → 1.x` API stability promise.

### Companion Packages under `packages/`

| Package Folder | PyPI Dist & Extra | License | Python User Entry | Core Integration & Runtime Strategy |
|---|---|---|---|---|
| `packages/symusic-fluidsynth/` | `symusic-fluidsynth`<br>`pip install "symusic[fluidsynth]"` | `LGPL-2.1-or-later` | `from symusic import FluidSynth` (PEP 562 lazy import) | Carries PR #132's FluidSynth 2.6+ backend (`interpolation`, `polyphony`, `gain`, `reverb`, `chorus`, `cpu_cores`, `library_path`, 256-track isolation, CC64, pitch bend, GM fallback, `stop_token`); reads `Score` **zero-copy** via `c_score_abi.h` (`SymusicCScore`) and exposes a C99 library usable by C++, Go, Node, and Python |
| `packages/symusic-prestosynth/` | `symusic-prestosynth`<br>`pip install "symusic[prestosynth]"` | `MIT` | `from symusic import PrestoSynth` (PEP 562 lazy import) | Keeps the fast lightweight MIT notes-only renderer alive and independently versioned (`sample_rate`, `quality`); reads `Score` **zero-copy** via `c_score_abi.h` and satisfies `symusic.Synthesizer` `Protocol` |
| `packages/symusic-abc/` | `symusic-abc`<br>`pip install "symusic[abc]"` | `GPL-2.0-or-later` | `Score.from_abc` / `read_abc` / `to_abc` / `write_abc` (thin lazy delegation) | Carries PR #130's staging/tune-isolation/EOT/warning work (`ABCConversionWarning`), invoking `abc2midi`/`midi2abc` in a per-call subprocess on Python (isolates `abcmidi` globals & `exit()`, 320 KB, measured 3,841 files/s on 8-thread Linux); Node/Browser can reuse unmodified `abcmidi` compiled to WASI `.wasm` (188 KB, 0 MB extra runtime) |

- **Why explicit backend classes (`FluidSynth` / `PrestoSynth`) instead of `Synthesizer(backend=..., config={...})`:** Backends have fundamentally different settings (`FluidSynth` has `fluid_interp` / `reverb` / `cpu_cores`; `PrestoSynth` has `quality`; future `VST3`/`GPU` backends may not even take a SoundFont). Separate classes keep 100% static typing and IDE completion with zero untyped `dict`s, extras honestly name the exact backend & license (no ambiguous `symusic[synth]` or accidental GPL `symusic[all]`), and downstream code accepts any renderer via `symusic.Synthesizer` (`typing.Protocol` enforcing `sample_rate` + `render(score, *, channels=..., sample_frames=..., tail_seconds=...) -> NDArray[np.float32]`).

```python
# Default `pip install symusic` is 100% pure MIT (~1-2 MB, zero LGPL/GPL).
# Install backends explicitly by name:
#   pip install "symusic[fluidsynth]"   # LGPL-2.1-or-later
#   pip install "symusic[prestosynth]"  # MIT
#   pip install "symusic[abc]"          # GPL-2.0-or-later
from symusic import FluidSynth, Score, Synthesizer, download_soundfont, write_wav

score = Score.read_midi("piece.mid")
synth = FluidSynth(download_soundfont(), sample_rate=48000, interpolation="highest")


def render_wav(s: Score, backend: Synthesizer, path: str) -> None:
    audio = backend.render(
        s, sample_frames=30 * backend.sample_rate
    )  # zero-copy __symusic_c_score__()
    write_wav(path, audio, backend.sample_rate)
```

### Shared Pure-MIT SoundFont Manifest & WAV Base (`assets/soundfonts.json`)

- **Zero `libcurl` / TLS in C++ core.** One declarative manifest **`assets/soundfonts.json`** (preset IDs, URLs, SHA-384 digests, licenses) lives in core `symusic` and drives a ~50-line native-stdlib fetcher per binding (`urllib`+`hashlib` in Python, `net/http`+`crypto/sha512` in Go, `fetch`+WebCrypto in Node/Bun), shared across every SoundFont synth backend. `download_soundfont(force=True)` downloads to a temp file and verifies the SHA-384 digest before atomically replacing the cached file.
- **Shared WAV & `RenderOptions` contract:** Zero-dependency MIT `AudioBuffer` / `to_wav()` / `write_wav()` (`Pcm16` default, `Float32` optional) and `RenderOptions` (`channels`, `sample_frames`, `tail_seconds`, `stop_token`) stay in core `symusic`, while FluidSynth's dynamic loader (`explicit library_path -> co-located/bundled via dladdr/GetModuleHandleExW -> system fallback`, CMake 3.25+ `SYMUSIC_FLUIDSYNTH_BUILD_BUNDLED`) and `fluidsynth.wasm` backend seam live inside `packages/symusic-fluidsynth/`.
