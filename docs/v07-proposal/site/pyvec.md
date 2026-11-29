---
title: pyvec
---

<TrackBanner
  track="Standalone pyvec v0.2"
  version="0.7 · Python Only"
  versionTone="purple"
  title="pyvec"
  summary="Zero-dependency single-header C++20 rewrite of 0.6 pyvec (with a Rust Miri undefined-behavior-verified twin), isolated inside bindings/python/ to eliminate reference cycles and 2.4 MB slice retention."
/>

<div class="rev-strip">
  <span><strong>Direct links:</strong> <a href="/headers.html#pyvec-hpp">Full <code>pyvec.hpp</code> header</a> · <a href="/headers.html#layout-pyvec">Repo layout</a> · <a href="/headers.html#cmake-options">CMake <code>PYVEC_*</code> options</a></span>
</div>

<PyVecSvg />

## `pyvec v0.2` Public Interface (`<pyvec/pyvec.hpp>`)

```cpp
namespace pyvec {

// Normalized C++ slice spec (step != 0; Python bindings normalize negative indices via slice::compute)
struct Slice {
    std::size_t    start = 0;
    std::size_t    count = 0;
    std::ptrdiff_t step  = 1;
};

template<typename T>
class PyVec {
public:
    using value_type      = T;
    using handle_type     = std::shared_ptr<T>;
    using iterator        = /* random-access value iterator (T&) */;
    using const_iterator  = /* random-access const value iterator (const T&) */;
    using shared_iterator = /* random-access handle iterator (handle_type) */;

    PyVec() = default;
    PyVec(const PyVec& other);              // Deep copy, matching std::vector
    PyVec(PyVec&& other) noexcept = default;
    PyVec& operator=(const PyVec& other);
    PyVec& operator=(PyVec&& other) noexcept = default;
    static PyVec adopt(std::vector<T>&& vec);   // O(1) adopt into Mode::Flat

    // Capacity, layout queries & value borrows (valid until next structural change)
    [[nodiscard]] std::size_t size() const noexcept;
    // Zero-alloc Copy-on-Write (CoW) pin for C99 zero-copy Flat export (atomic export_pins; Global Interpreter Lock (GIL)-free dtor)
    class FlatPin {
    public:
        [[nodiscard]] explicit operator bool() const noexcept;
        [[nodiscard]] const T*    data() const noexcept;
        [[nodiscard]] std::size_t size() const noexcept;
    };

    [[nodiscard]] bool        empty() const noexcept;
    void                      reserve(std::size_t cap);
    void                      swap(PyVec& other) noexcept;
    [[nodiscard]] bool        is_flat() const noexcept;       // True only in Mode::Flat
    [[nodiscard]] FlatPin     try_share_flat() const noexcept;// O(1), 0 allocs; empty if Paged/Mixed
    [[nodiscard]] T*          flat_data();                    // Triggers Copy-on-Write (CoW) detach if pinned
    [[nodiscard]] const T*    flat_data() const noexcept;     // nullptr unless Flat
    [[nodiscard]] T&          operator[](std::size_t i);
    [[nodiscard]] const T&    operator[](std::size_t i) const;
    [[nodiscard]] T&          at(std::size_t i);              // Throws std::out_of_range
    [[nodiscard]] const T&    at(std::size_t i) const;
    [[nodiscard]] T&          front();
    [[nodiscard]] const T&    front() const;
    [[nodiscard]] T&          back();
    [[nodiscard]] const T&    back() const;

    // Value iterators (T&) & shared-handle iterators (handle_type, backing Python __iter__)
    iterator        begin();                 iterator        end(); // Non-const triggers CoW detach if pinned
    const_iterator  begin() const noexcept;  const_iterator  end() const noexcept;
    const_iterator  cbegin() const noexcept; const_iterator  cend() const noexcept;
    shared_iterator share_begin();           shared_iterator share_end(); // Upgrades Flat -> PagedDirect once

    // Single-element sharing, replacement & mutation
    [[nodiscard]] handle_type share(std::size_t i);        // Non-const: may upgrade Flat -> PagedDirect
    void                      set_shared(std::size_t i, handle_type handle);
    void                      push_back(const T& value);
    void                      push_back(T&& value);
    template<typename... Args>
    T&                        emplace_back(Args&&... args);
    void                      push_back_shared(handle_type handle); // Zero cycles on self/cross-list
    void                      insert(std::size_t pos, const T& value);
    void                      insert(std::size_t pos, T&& value);
    void                      insert_shared(std::size_t pos, handle_type handle);
    [[nodiscard]] handle_type pop(std::size_t pos);        // Remove and return handle
    void                      erase(std::size_t pos);
    template<typename Pred>
    std::size_t               erase_if(Pred pred);         // Single-pass O(N) compaction (StoragePolicy)
    void                      clear() noexcept;

    // Bulk extend & single-pass O(N) slice operations (safe on self-alias `a.extend_shared(a)` / `a[:] = a`)
    void                      extend(std::span<const T> values);                  // Stays Flat if Flat
    void                      extend_shared(PyVec& other);                        // Self-safe handle share
    void                      extend_shared(std::span<const handle_type> handles);
    [[nodiscard]] PyVec       slice_shared(Slice s);                              // Retains only touched 4KB pages
    void                      replace_slice_shared(Slice s, PyVec& other);        // Contiguous splice or strided replace
    void                      replace_slice_shared(Slice s, std::span<const handle_type> handles);
    void                      erase_slice(Slice s);                               // Single-pass O(N) range/strided erase

    // Member reorders move slot handles (preserving identity); is_sorted shortcut + std::stable_sort
    template<typename Compare = std::less<T>>
    void                      sort(Compare comp = {});
    void                      permute(std::span<const std::size_t> order);        // Atomic reorder for Python sort(key=...)
    void                      reverse();

    // Explicit share path backing Python shallow copy (new container, shared element handles)
    [[nodiscard]] PyVec       shallow_copy();
    bool                      operator==(const PyVec& other) const;
};

// Thread-local 4KB page-pool allocator for standalone Python Note(...) allocations
template<typename T, typename... Args>
[[nodiscard]] std::shared_ptr<T> make_pinned(Args&&... args);

} // namespace pyvec
```

## Contract & Repository Layout (`pyvec` C++ / Rust Dual Monorepo)

| Operation | Contract (`v0.2`) |
|---|---|
| **Value vs shared insert** | `push_back`/`emplace_back`/`extend` create independent elements (preserving `Flat`). `push_back_shared`/`extend_shared` share existing handles across slots/lists with zero strong cycles. |
| **Copy vs `shallow_copy`** | Copy constructor is **deep** (aligns with `std::vector`). Python shallow copy uses explicit `shallow_copy()`. |
| **`share(i)` & `try_share_flat()`** | `share(i)` returns `std::shared_ptr<T>` (detaches CoW first if pinned, then may upgrade `Flat → PagedDirect`; out of range throws `std::out_of_range` unchanged). `try_share_flat()` returns an O(1) zero-allocation `FlatPin` (`export_pins` `acquire`/`release`, Global Interpreter Lock (GIL)-free destructor) for zero-copy C99 `Flat` numeric export (C++ precondition: no live mutable `T&` borrows when pinning); `flat_data()` is non-null **only** in `Flat` mode. |
| **Reorders & `permute`** | Member `sort`, `permute` (validating permutation for single-pass Python `sort(key=...)`), `reverse`, `insert`, `erase`, `erase_if` move slot handles so external `Note` references keep identity; `std::sort(v.begin(), v.end())` swaps values instead. |
| **Slices & `erase_slice`** | `slice_shared` retains only the 4KB pages holding sliced elements (**4.1 KB** vs 2.4 MB); `replace_slice_shared` is self-alias safe (`a[:] = a`); `erase_slice` compacts in one O(N) pass. |
| **Safety & Threads** | Mode upgrades & owner registration commit after allocations succeed (`std::bad_alloc` leaves state unchanged). Concurrent reads on unmutated lists are safe; pages may free on another thread; a `const` list does not make shared elements read-only. |

<DetailBox title="Dual C++/Rust Repo Layout, Prototype Benchmarks & Why notes.contiguous() Is Omitted">

```text
pyvec/
  CMakeLists.txt & CMakePresets.json # Root CMake 3.21+ entry (pyvec::pyvec) + presets
  Cargo.toml                         # Root Rust workspace (Miri verification)
  LICENSE                            # Dual-licensed MIT OR Apache-2.0
  spec/                              # Shared invariants (3-state monotonicity, TaggedPtr, FlatPin CoW, zero cycles)
  cpp/
    include/pyvec/pyvec.hpp          # Zero-dependency C++20 single header + make_pinned<T>
    tests/                           # Self-reinsert, cross-list cycle, FlatPin CoW, AddressSanitizer (ASan) / UndefinedBehaviorSanitizer (UBSan)
  rust/
    pyvec/                           # Companion Rust crate with Miri verification
  bench/ & tools/                    # Shared Bun Pull Request (PR) benchmark harness & tools/check.py
```

| Workload (`-O3`, passes AddressSanitizer / UndefinedBehaviorSanitizer) | `pyvec v0.2` | Baseline |
|---|---|---|
| Bulk 200k `Note` (`adopt` + RAM) | **12.0 B/el**, `adopt` **0.02 µs** | Matches `std::vector`; **40% less RAM** vs `pyvec 0.6` (20 B/el) |
| 1-element slice retention | **4.1 KB** | vs **2.4 MB** (**580× reduction**) |
| External 10k append / 200k scan / random / `PagedDirect kCap=256` | **44.9 µs** / **241.6 µs** / **1,664 µs** / **262.2 µs** | **8.4×** vs ExtTable / **1.69×** / **1.40×** / **1.25×** vs `kCap=339` |
| Sort 200k (`is_sorted` + `std::stable_sort`) | Random **11.11 ms**, sorted **0.225 ms** | **25% faster** random & **15% faster** sorted vs `gfx::timsort` |

- **Why Python-only (and why we keep the `pyvec` name)**: Only Python combines slow interpreter loops with deterministic CPython reference counting; JavaScript / TypeScript and Go keep `Score`/`Track`/events natively on the host and only cross into C++ for MIDI/ABC I/O and FluidSynth (see [4-Host Matrix](/bindings.html)).
- **No `notes.contiguous()`**: In-place compaction would silently sever live external `Note` references; `score.copy()` / `copy.deepcopy()` rebuilds `Flat` storage unless internal aliases exist, and bulk callers use `EventList.from_numpy(...)`.

</DetailBox>
