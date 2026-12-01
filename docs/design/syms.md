# SYMS binary format

SYMS is symusic's own binary encoding of a score, a track, a track list or an event list. Python pickles these containers as SYMS bytes, and companion packages such as `symusic-fluidsynth` receive scores as SYMS bytes instead of sharing C++ objects across extension modules. The encoding contains no pointers or offsets, so the bytes can cross processes, languages and allocators unchanged.

SYMS is a transfer format, not a storage format. Use MIDI to keep a score across symusic versions.

## API

| Language | Encode | Decode |
|---|---|---|
| C++ | `vec<u8> Score<T>::to_bytes() const` | `static Score<T> Score<T>::from_bytes(std::span<const u8>)` |
| Python | `Score.to_bytes() -> bytes` | `Score.from_bytes(data, *, ttype=None)` |

`Score<T>::from_bytes` decodes in the unit stored in the bytes and converts the result to `T` with `Score::to` when the units differ. Python `Score.from_bytes` returns the stored unit when `ttype` is `None`, and accepts any C-contiguous buffer. Tracks, track lists and event lists are encoded only for pickling and have no public byte methods.

The implementation is `src/io/syms.h` and `src/io/syms.cpp`, in namespace `symusic::detail::syms`; the Python adapters are in `bindings/python/src/syms_io.h`.

## Versioning

`SYMS_VERSION` in `include/symusic/score.h` is an integer independent of the symusic version. It changes only in a symusic minor release, and only when the layout changes. A reader accepts exactly its own version and raises `std::invalid_argument` (Python `ValueError`) naming both versions otherwise. There is no migration between versions. A companion package therefore pins `symusic>=0.X,<0.X+1` and links the core of the same minor release.

## Layout

All integers are little-endian, signed integers are two's complement, and floats are IEEE 754 binary32. Nothing is aligned or padded except the header's last two bytes, and a reader makes no alignment assumption about the input buffer.

A buffer holds a 24-byte header followed by the root value, written depth-first. Every list and every string starts with its length as a `u64`.

### Header

| Offset | Type | Field | Rule |
|---:|---|---|---|
| 0 | `u8[4]` | `magic` | `"SYMS"` (`53 59 4D 53`) |
| 4 | `u32` | `version` | `SYMS_VERSION`, currently 1 |
| 8 | `u64` | `total_size` | Length of the whole buffer in bytes |
| 16 | `i32` | `ticks_per_quarter` | A valid `Score` tpq for a `Score` root; 0 for every other root |
| 20 | `u8` | `ttype` | 0 `Tick`, 1 `Quarter`, 2 `Second` |
| 21 | `u8` | `root_kind` | See [roots](#roots) |
| 22 | `u8[2]` | padding | Zero |

### Roots

A buffer encodes exactly one root. Single events are not roots; Python pickles them as their constructor arguments.

| `root_kind` | Root | Body |
|---:|---|---|
| 0 | `Score` | `tempos`, `time_signatures`, `key_signatures`, `markers` as event lists, then `tracks` as a track list |
| 1 | `Track` | `name` string, `program` `u8`, `is_drum` `u8` (0 or 1), then `notes`, `controls`, `pitch_bends`, `lyrics` as event lists |
| 2 | Track list | `u64` count, then that many tracks |
| 3–10 | Event list | `u64` count, then that many records of one event kind |

The event-list roots are 3 `Note`, 4 `ControlChange`, 5 `PitchBend`, 6 `Tempo`, 7 `TimeSignature`, 8 `KeySignature`, 9 `Pedal` and 10 `TextEvent`. A score's and a track's lists use the same encoding as an event-list root's body, without a header. A string is a `u64` byte length followed by that many UTF-8 bytes.

### Records

A record holds the event's fields in the order of `event_fields<E>` (`include/symusic/detail/event_fields.h`), each at its own width:

| Event | Size | Fields |
|---|---:|---|
| `Note` | 10 | time, duration, `pitch` `i8`, `velocity` `i8` |
| `ControlChange` | 6 | time, `number` `u8`, `value` `u8` |
| `PitchBend` | 8 | time, `value` `i32` |
| `Tempo` | 8 | time, `mspq` `i32` |
| `TimeSignature` | 6 | time, `numerator` `u8`, `denominator` `u8` |
| `KeySignature` | 6 | time, `fifths` `i8`, `minor` `u8` (0 or 1) |
| `Pedal` | 8 | time, duration |
| `TextEvent` | 12 + length | time, `text` string |

A time or duration is 4 bytes: the `i32` value in `Tick`, the bits of the `f32` value in `Quarter` and `Second`.

The C++ test `tests/cpp/test_syms.hpp` holds a 208-byte reference score written out field by field, which the encoder must reproduce byte for byte; `tests/fuzz/corpus/syms/` holds valid buffers of every root kind.

## Encoding

The encoder walks the value twice with the same code: the first pass adds up the size, the second writes into a buffer allocated once at that size. Encoding checks every field against the event constructors' rules and every string as UTF-8, and raises `std::invalid_argument` otherwise. A size that does not fit in `size_t` raises `std::overflow_error`.

## Decoding

The decoder reads the buffer front to back through a cursor that bounds-checks every read, and returns no partial result. It checks:

1. The header: length of at least 24 bytes, magic, version, `total_size` equal to the buffer length, zero padding, `ttype`, `root_kind` (and the root the caller asked for), and `ticks_per_quarter`.
2. Each count before it allocates: a count must not exceed the remaining bytes divided by the smallest encoded item (an empty track is 42 bytes, a text event 12), so a count read from the buffer can never allocate more than the buffer's size.
3. Each string as UTF-8, `is_drum` as 0 or 1, and `program` and each event field through the same validators as the C++ and Python constructors.
4. That the root value ends exactly at the end of the buffer.

Every rejection raises `std::invalid_argument` (Python `ValueError`) naming the field.
