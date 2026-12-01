---
title: pyvec
---

<TrackBanner
  track="独立仓 pyvec v0.2"
  version="0.7 · Python 专用"
  versionTone="purple"
  title="pyvec"
  summary="零依赖单头文件 C++20 容器（pyvec v0.2 架构重写），仅在 bindings/python/ 内部使用，消除循环引用与 2.4 MB 切片内存滞留。"
/>

<div class="rev-strip">
  <span><strong>快速直达：</strong><a href="/zh/headers.html#pyvec-hpp">完整 <code>pyvec.hpp</code> 头文件</a> · <a href="/zh/headers.html#layout-pyvec">仓库目录结构</a> · <a href="/zh/headers.html#cmake-options">CMake <code>PYVEC_*</code> 入参</a></span>
</div>

<PyVecSvg />

## `pyvec v0.2` 接口定义 (`<pyvec/pyvec.hpp>`)

```cpp
namespace pyvec {

// 归一化 C++ 切片规格（step != 0；Python 负索引在绑定层经 slice::compute 归一化后传入）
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
    using iterator        = /* 随机访问值迭代器 (T&) */;
    using const_iterator  = /* 随机访问只读值迭代器 (const T&) */;
    using shared_iterator = /* 随机访问共享句柄迭代器 (handle_type) */;

    PyVec() = default;
    PyVec(const PyVec& other);              // 深拷贝，语义对齐 std::vector
    PyVec(PyVec&& other) noexcept = default;
    PyVec& operator=(const PyVec& other);
    PyVec& operator=(PyVec&& other) noexcept = default;
    explicit PyVec(std::vector<T>&& vec) noexcept;   // O(1) 接管连续 vector，初始为 Mode::Flat

    // 容量、内存形态查询与值借用（下次结构变更前有效）
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool        empty() const noexcept;
    void                      reserve(std::size_t cap);
    void                      swap(PyVec& other) noexcept;
    [[nodiscard]] bool        is_flat() const noexcept;       // 仅在 Mode::Flat 为 true
    [[nodiscard]] T*          flat_data() noexcept;           // 非 Flat 返回 nullptr
    [[nodiscard]] const T*    flat_data() const noexcept;     // 非 Flat 返回 nullptr
    [[nodiscard]] T&          operator[](std::size_t i);
    [[nodiscard]] const T&    operator[](std::size_t i) const;
    [[nodiscard]] T&          at(std::size_t i);              // 越界抛 std::out_of_range
    [[nodiscard]] const T&    at(std::size_t i) const;
    [[nodiscard]] T&          front();
    [[nodiscard]] const T&    front() const;
    [[nodiscard]] T&          back();
    [[nodiscard]] const T&    back() const;

    // 值迭代器（T&）与共享句柄迭代器（handle_type，支撑 Python __iter__）
    iterator        begin() noexcept;        iterator        end() noexcept;
    const_iterator  begin() const noexcept;  const_iterator  end() const noexcept;
    const_iterator  cbegin() const noexcept; const_iterator  cend() const noexcept;
    shared_iterator share_begin();           shared_iterator share_end(); // 仅首次触发 Flat -> PagedDirect

    // 单元素句柄借出、替换与增删
    [[nodiscard]] handle_type at_shared(std::size_t i);    // 非 const：首次 at_shared 可能升级至 PagedDirect
    void                      set_shared(std::size_t i, handle_type handle);
    void                      push_back(const T& value);
    void                      push_back(T&& value);
    template<typename... Args>
    T&                        emplace_back(Args&&... args);
    void                      push_back_shared(handle_type handle); // 跨表/自插入均无引用环
    void                      insert(std::size_t pos, const T& value);
    void                      insert(std::size_t pos, T&& value);
    void                      insert_shared(std::size_t pos, handle_type handle);
    [[nodiscard]] handle_type pop_shared(std::size_t pos); // 移除并返回句柄
    void                      erase(std::size_t pos);
    template<typename Pred>
    std::size_t               erase_if(Pred pred);         // 单趟 O(N) 压缩
    void                      clear() noexcept;

    // 批量 append_range 与单趟 O(N) 切片操作（自别名安全：`a.extend_shared(a)` / `a[:] = a`）
    template<std::ranges::input_range R>
    void                      append_range(R&& values);                           // Flat 下保持 Flat
    void                      extend_shared(PyVec& other);                        // 批量共享句柄（自追加安全）
    void                      extend_shared(std::span<const handle_type> handles);
    [[nodiscard]] PyVec       slice_shared(Slice s);                              // 仅保留被切片触及的 4KB 页
    void                      replace_slice_shared(Slice s, PyVec& other);        // 连续拼接或等长步长替换
    void                      replace_slice_shared(Slice s, std::span<const handle_type> handles);
    void                      erase_slice(Slice s);                               // 单趟 O(N) 区间 / 步长删除

    // 成员重排移动槽位句柄（保持已发出 handle_type 指向原对象）；内置 std::is_sorted 短路 + std::stable_sort
    template<typename Compare = std::less<>>
    void                      sort(Compare comp = {});
    void                      permute(std::span<const std::size_t> order);        // 原子置换，支撑 Python sort(key=...)
    void                      reverse();

    // 供 Python 浅拷贝使用的显式共享拷贝路径（新容器，共享全部元素句柄）
    [[nodiscard]] PyVec       shallow_copy();
    bool                      operator==(const PyVec& other) const;
};

// 约 20 行线程局部 4KB 页池分配器（标准别名 std::shared_ptr<T>），服务于 <= 64 B 的平凡析构类型；
// 非平凡类型（如 TextEvent）直接退回 std::make_shared<T>。
template<typename T, typename... Args>
[[nodiscard]] std::shared_ptr<T> make_handle(Args&&... args);

} // namespace pyvec
```

## 行为契约与仓库目录布局 (`pyvec`)

| 操作 | `v0.2` 契约 |
|---|---|
| **值插入 vs 共享插入** | `push_back`/`emplace_back`/`append_range` 写入独立元素（保持 `Flat`）；`push_back_shared`/`extend_shared` 跨槽位/跨表共享同一句柄且绝无强引用环。 |
| **拷贝 vs `shallow_copy`** | 拷贝构造为**深拷贝**（对齐 `std::vector`）；Python 浅拷贝走显式 `shallow_copy()`。 |
| **`at_shared(i)` 与 `flat_data()`** | `at_shared(i)` 返回 `std::shared_ptr<T>`（首次调用可按需升级 `Flat → PagedDirect`；越界抛 `std::out_of_range` 且不改状态）。`flat_data()` 仅在 `Flat` 模式非空，供 NumPy、私有 `zpp_bits` pickle 与拷贝型 `SymusicCScore` 快照做快速线性拷贝，无需原子 CoW 钉住计数。 |
| **重排与 `permute`** | 成员 `sort`、`permute`（校验置换后原子重排，支撑单趟求值的 Python `sort(key=...)`）、`reverse`、`insert`、`erase`、`erase_if` 移动槽位句柄并保持外部 `Note` 身份；泛型 `std::sort(v.begin(), v.end())` 交换值而不保身份。 |
| **切片与 `erase_slice`** | `slice_shared` 仅保留被触及的 4KB 页（**4.1 KB** 对比 2.4 MB）；`replace_slice_shared` 自别名安全（`a[:] = a`）；`erase_slice` 单趟 O(N) 压缩。 |
| **异常安全与并发** | 模式升级与外部所有者登记在分配全成功后提交（`std::bad_alloc` 保持原状态）；无写线程时并发读安全，页可在其他线程释放；`const` 容器不限制外部已持有的句柄修改元素。 |

<DetailBox title="仓库目录布局、原型实测基准与不公开 notes.contiguous() 的原因">

```text
pyvec/
  CMakeLists.txt & CMakePresets.json # CMake 3.21+ 入口（pyvec::pyvec）+ 标准 presets
  LICENSE                            # MIT OR Apache-2.0 双许可
  include/pyvec/pyvec.hpp            # 零依赖 C++20 单头文件 + make_handle<T>
  tests/                             # 自插入、跨表循环、is_flat、抛异常类型、AddressSanitizer (ASan) / UndefinedBehaviorSanitizer (UBSan)
  bench/                             # 共享 PR 基准套件
```

| 基准负载（`-O3`，全通过 AddressSanitizer / UndefinedBehaviorSanitizer） | `pyvec v0.2` | 基线对比 |
|---|---|---|
| 20 万 `Note` 批量导入（`PyVec(std::vector&&)` + 内存） | **12.0 B/元素**，移入 **0.02 µs** | 持平 `std::vector`；比旧 `pyvec 0.6`（20 B/元素）**省 40% 内存** |
| 单元素切片内存滞留 | **4.1 KB** | 对比 **2.4 MB**（**降 580×**） |
| 外部 1 万追加 / 20 万扫描 / 随机 / `PagedDirect kCap=256` | **44.9 µs** / **241.6 µs** / **1,664 µs** / **262.2 µs** | 快于 ExtTable **8.4×** / **1.69×** / **1.40×** / 快于 `kCap=339` **1.25×** |
| 20 万排序（`is_sorted` + `std::stable_sort`） | 随机 **11.11 ms**，有序 **0.225 ms** | 随机快 **25%**、有序快 **15%**（对比 `gfx::timsort`） |
| 独立 20 万 `Note<Tick>`（`make_handle<T>`，交错 64B PyObj） | **12.1 B/音符**、顺序 **150 µs**、随机 **720 µs**、析构 **0.81 ms** | 对比 `std::make_shared`：**省 4.0× 内存**（48 B）、顺序快 **10.9×** (GCC) / **5.2×** (Clang)、随机快 **2.4–3.2×**、析构快 **2.3–5.5×** |

- **为什么仅 Python 需要（也因此保留 `pyvec` 原名）**：只有 Python 兼具解释器循环慢与确定性引用计数；JavaScript / TypeScript 与 Go 直接在宿主侧原生持有 `Score`/`Track`/事件，仅 MIDI/ABC 读写与 FluidSynth 调 C++（详见[多端矩阵](/zh/bindings.html)）。
- **不公开 `notes.contiguous()`**：原地压缩会静默切断外部存活的 `Note` 引用；`score.copy()` / `copy.deepcopy()` 在无内部共享时默认重建 `Flat`，批量构建使用 `EventList.from_numpy(...)`。

</DetailBox>
