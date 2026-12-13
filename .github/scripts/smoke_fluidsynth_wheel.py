"""Smoke-test an installed symusic-fluidsynth wheel with its bundled FluidSynth.

Does not require symusic to be published on PyPI yet: it verifies that the
bundled shared libraries and all third-party license notices are packaged inside
symusic_fluidsynth/_vendor/, confirms no Windows .lib import libraries leaked
into site-packages/lib/, and instantiates FluidSynth both with an explicit
bundled library_path (preventing silent fallback to any system FluidSynth) and
via default discovery.
"""

from __future__ import annotations

import struct
import sys
import tempfile
from pathlib import Path

import symusic_fluidsynth
from symusic_fluidsynth import FluidSynth


def _chunk(fourcc: bytes, payload: bytes) -> bytes:
    pad = b"\x00" if len(payload) % 2 else b""
    return fourcc + struct.pack("<I", len(payload)) + payload + pad


def _list_chunk(fourcc: bytes, body: bytes) -> bytes:
    return _chunk(b"LIST", fourcc + body)


def _write_minimal_sf2(path: Path) -> None:
    """Write a minimal spec-valid SF2 containing one short PCM16 sample."""
    info = _list_chunk(
        b"INFO",
        _chunk(b"ifil", struct.pack("<HH", 2, 1))
        + _chunk(b"isng", b"EMU8000\x00")
        + _chunk(b"INAM", b"smoke\x00"),
    )
    n_samples = 64
    samples = [0] * (n_samples + 46)
    samples[16] = 16000
    samples[32] = -16000
    sdta = _list_chunk(
        b"sdta", _chunk(b"smpl", struct.pack(f"<{len(samples)}h", *samples))
    )
    phdr = struct.pack(
        "<20sHHHIII", b"Piano\x00".ljust(20, b"\x00"), 0, 0, 0, 0, 0, 0
    ) + struct.pack("<20sHHHIII", b"EOP\x00".ljust(20, b"\x00"), 0, 0, 1, 0, 0, 0)
    pbag = struct.pack("<HH", 0, 0) + struct.pack("<HH", 1, 0)
    pmod = b"\x00" * 10
    pgen = struct.pack("<HH", 41, 0) + struct.pack("<HH", 0, 0)
    inst = struct.pack("<20sH", b"Sine\x00".ljust(20, b"\x00"), 0) + struct.pack(
        "<20sH", b"EOI\x00".ljust(20, b"\x00"), 1
    )
    ibag = struct.pack("<HH", 0, 0) + struct.pack("<HH", 1, 0)
    imod = b"\x00" * 10
    igen = struct.pack("<HH", 53, 0) + struct.pack("<HH", 0, 0)
    shdr = struct.pack(
        "<20sIIIIIBbHH",
        b"S0\x00".ljust(20, b"\x00"),
        0,
        n_samples,
        8,
        48,
        44100,
        60,
        0,
        0,
        1,
    ) + struct.pack(
        "<20sIIIIIBbHH",
        b"EOS\x00".ljust(20, b"\x00"),
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
    )
    pdta = _list_chunk(
        b"pdta",
        _chunk(b"phdr", phdr)
        + _chunk(b"pbag", pbag)
        + _chunk(b"pmod", pmod)
        + _chunk(b"pgen", pgen)
        + _chunk(b"inst", inst)
        + _chunk(b"ibag", ibag)
        + _chunk(b"imod", imod)
        + _chunk(b"igen", igen)
        + _chunk(b"shdr", shdr),
    )
    path.write_bytes(_chunk(b"RIFF", b"sfbk" + info + sdta + pdta))


def main() -> int:
    assert symusic_fluidsynth.__version__, "empty __version__"
    pkg_dir = Path(symusic_fluidsynth.__file__).resolve().parent
    vendor_dir = pkg_dir / "_vendor" / "fluidsynth"
    assert vendor_dir.is_dir(), f"missing bundled vendor dir: {vendor_dir}"

    expected_notices = {
        "THIRD_PARTY_NOTICES.txt",
        "FluidSynth.txt",
        "libsndfile.txt",
        "libogg.txt",
        "libvorbis.txt",
        "GCEM.txt",
    }
    present = {p.name for p in vendor_dir.iterdir()}
    missing_notices = expected_notices - present
    assert not missing_notices, f"missing notices: {sorted(missing_notices)}"

    licenses_dir = pkg_dir / "_vendor" / "licenses"
    assert licenses_dir.is_dir(), f"missing static licenses dir: {licenses_dir}"
    expected_static = {"symusic.txt", "fmt.txt", "minimidi.txt", "nanobind.txt"}
    missing_static = expected_static - {p.name for p in licenses_dir.iterdir()}
    assert not missing_static, f"missing static licenses: {sorted(missing_static)}"

    leaked_lib_dir = pkg_dir.parent / "lib"
    if leaked_lib_dir.is_dir():
        leaked = [
            p.name
            for p in leaked_lib_dir.iterdir()
            if p.name.lower().startswith(("libfluidsynth", "sndfile"))
        ]
        assert not leaked, (
            f"unexpected import libraries leaked into site-packages/lib: {leaked}"
        )

    if sys.platform == "win32":
        expected_libs = ("libfluidsynth-3.dll", "sndfile.dll")
    elif sys.platform == "darwin":
        expected_libs = ("libfluidsynth.3.dylib", "libsndfile.1.dylib")
    else:
        expected_libs = ("libfluidsynth.so.3", "libsndfile.so.1")
    for lib in expected_libs:
        assert (vendor_dir / lib).is_file(), (
            f"missing bundled library: {vendor_dir / lib}"
        )

    bundled_lib = vendor_dir / expected_libs[0]
    with tempfile.TemporaryDirectory() as tmp:
        sf2 = Path(tmp) / "smoke.sf2"
        _write_minimal_sf2(sf2)

        # Explicitly load the bundled library first so a broken bundled binary
        # cannot silently fall back to a system-installed FluidSynth.
        explicit = FluidSynth(sf2, sample_rate=44100, library_path=bundled_lib)
        assert explicit.sample_rate == 44100
        assert explicit.soundfont == sf2
        del explicit

        # Also verify default co-located discovery.
        discovered = FluidSynth(sf2, sample_rate=44100)
        assert discovered.sample_rate == 44100
        assert discovered.soundfont == sf2
        del discovered

        missing_sf2 = Path(tmp) / "does-not-exist.sf2"
        try:
            FluidSynth(missing_sf2, sample_rate=44100, library_path=bundled_lib)
        except (FileNotFoundError, RuntimeError, ValueError):
            pass
        else:
            msg = "FluidSynth accepted a non-existent SoundFont path"
            raise AssertionError(msg)

    print(
        f"fluidsynth wheel smoke ok: symusic-fluidsynth "
        f"{symusic_fluidsynth.__version__} on Python {sys.version.split()[0]}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
