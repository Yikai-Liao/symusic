# SYMS binary format

SYMS is symusic's own binary encoding of a score, a track, a track list or an event list. Python pickles these containers as SYMS bytes, and companion packages such as `symusic-fluidsynth` receive scores as SYMS bytes instead of sharing C++ objects across extension modules. The encoding contains no pointers: a reader bounds-checks every offset before it uses it, and the bytes can cross processes, languages and allocators unchanged.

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

All integers are little-endian, signed integers are two's complement, and floats are IEEE 754 binary32. A reader makes no alignment assumption about the input buffer and loads every multi-byte field with `memcpy`.

A buffer holds a 32-byte header, a directory of 24-byte section entries, and the sections:

```text
[header 32 B][directory 24 B x section_count][section 0][pad][section 1][pad] ...
```

### Header

| Offset | Type | Field | Rule |
|---:|---|---|---|
| 0 | `u8[4]` | `magic` | `"SYMS"` (`53 59 4D 53`) |
| 4 | `u32` | `version` | `SYMS_VERSION`, currently 1 |
| 8 | `u64` | `total_size` | Length of the whole buffer in bytes |
| 16 | `i32` | `ticks_per_quarter` | A valid `Score` tpq for a `Score` root; 0 for every other root |
| 20 | `u8` | `ttype` | 0 `Tick`, 1 `Quarter`, 2 `Second` |
| 21 | `u8` | `root_kind` | See [roots](#roots) |
| 22 | `u16` | `section_count` | Fixed per root kind |
| 24 | `u8[8]` | padding | Zero |

### Roots

A buffer encodes exactly one root. Single events are not roots; Python pickles them as their constructor arguments.

| `root_kind` | Root | Sections, in directory order |
|---:|---|---|
| 0 | `Score` | `Score`, `Track`, `Note`, `Control`, `PitchBend`, `Tempo`, `TimeSignature`, `KeySignature`, `Text`, `StringBlob` |
| 1 | `Track` | `Track`, `Note`, `Control`, `PitchBend`, `Text`, `StringBlob` |
| 2 | Track list | Same as `Track` |
| 3 | Numeric event list | One section of the event kind |
| 4 | Text event list | `Text`, `StringBlob` |

Every section of a root is always present in the directory, even when it is empty. A `Score` root has exactly one `Score` record and a `Track` root exactly one `Track` record.

### Directory entry

| Offset | Type | Field | Rule |
|---:|---|---|---|
| 0 | `u16` | `kind` | The section kind expected at this position |
| 2 | `u16` | `record_size` | The fixed size of that kind |
| 4 | `u8[4]` | padding | Zero |
| 8 | `u64` | `offset` | 0 when `count` is 0; otherwise the [canonical position](#canonical-encoding) |
| 16 | `u64` | `count` | Number of records; byte length for `StringBlob` |

### Sections and records

| `kind` | Section | Record size | Record fields (byte offset: type) |
|---:|---|---:|---|
| 1 | `Score` | 80 | 0: `tracks` range, 16: `tempos` range, 32: `time_signatures` range, 48: `key_signatures` range, 64: `markers` range |
| 2 | `Track` | 88 | 0: `name` string, 16: `program` `u8`, 17: `is_drum` `u8` (0 or 1), 18: 6 padding bytes, 24: `notes` range, 40: `controls` range, 56: `pitch_bends` range, 72: `lyrics` range |
| 3 | `Note` | 12 | 0: time, 4: duration, 8: `pitch` `i8`, 9: `velocity` `i8`, 10: 2 padding bytes |
| 4 | `Control` | 8 | 0: time, 4: `number` `u8`, 5: `value` `u8`, 6: 2 padding bytes |
| 5 | `PitchBend` | 8 | 0: time, 4: `value` `i32` |
| 6 | `Tempo` | 8 | 0: time, 4: `mspq` `i32` |
| 7 | `TimeSignature` | 8 | 0: time, 4: `numerator` `u8`, 5: `denominator` `u8`, 6: 2 padding bytes |
| 8 | `KeySignature` | 8 | 0: time, 4: `fifths` `i8`, 5: `minor` `u8` (0 or 1), 6: 2 padding bytes |
| 9 | `Pedal` | 8 | 0: time, 4: duration |
| 10 | `Text` | 24 | 0: time, 4: 4 padding bytes, 8: `text` string |
| 11 | `StringBlob` | 1 | UTF-8 bytes of every string, concatenated |

A time or duration is 4 bytes: the `i32` value in `Tick`, the bits of the `f32` value in `Quarter` and `Second`. `Pedal` sections occur only in a numeric event list root; a `Text` section holds the score's markers and the tracks' lyrics, or the events of a text event list.

A range is a `u64 first` followed by a `u64 count` and selects records of the target section. A string is a `u64 offset` followed by a `u64 length` and selects bytes of `StringBlob`.

## Canonical encoding

Each value has exactly one valid encoding, and the reader rejects every other byte sequence. The rules:

- Every padding byte is zero.
- The first non-empty section starts right after the directory; each later non-empty section starts at the end of the previous one rounded up to a multiple of 8, and the gap bytes are zero. The buffer ends at the end of the last non-empty section, or right after the directory if every section is empty.
- Ranges are visited in this order: the `Score` record's ranges in field order, then each `Track` record's ranges in field order, in record order. Each range starts where the previous range into the same section ended, starting from 0 and including empty ranges; after the visit, every section is covered exactly.
- Strings are visited in this order: the `Track` names in record order, then the `Text` strings in record order. Each string starts where the previous one ended, starting from 0 and including empty strings, and together they cover `StringBlob` exactly.

So no two records share bytes, and no bytes go unused. The encoder writes this layout; the C++ test `tests/cpp/test_syms.hpp` holds a 506-byte reference score that must encode byte for byte, and `tests/fuzz/corpus/syms/` holds valid buffers of every root kind.

## Decoding

The decoder checks the structure before it allocates any memory proportional to a count read from the buffer, and returns no partial result. In order:

1. The header: length of at least 32 bytes, magic, version, `total_size` equal to the buffer length, zero padding, `ttype`, `root_kind` (and the root the caller asked for), `ticks_per_quarter`, `section_count`, and a directory that fits in the buffer.
2. The directory: each entry's kind, record size, zero padding, canonical offset, bounds and zero alignment gap; the last section ends at the end of the buffer.
3. The whole `StringBlob` as UTF-8, then every range and string reference in the canonical order, each track's `program`, `is_drum` and padding, the padding of each `Text` record, and that no string starts or ends inside a UTF-8 code point.
4. The event records: their padding, then each event built through its constructor, so field values follow the same rules as in the C++ and Python constructors.

Every rejection raises `std::invalid_argument` (Python `ValueError`) naming the field or section. Encoding a value whose size does not fit in `size_t` raises `std::overflow_error`.
