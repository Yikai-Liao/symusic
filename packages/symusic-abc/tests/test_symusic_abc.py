from __future__ import annotations

import os
import struct
import subprocess
import sys
import warnings
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import pytest

import symusic_abc
from symusic_abc import (
    ABCConversionWarning,
    ParseError,
    _bridge,
    abc_to_midi,
    midi_to_abc,
)

_PARENTS = Path(__file__).resolve().parents
REPO_ROOT = _PARENTS[3] if len(_PARENTS) > 3 else _PARENTS[-1]
TESTCASES_PATH = REPO_ROOT / "tests" / "testcases"
ABC_PATHS = sorted((TESTCASES_PATH / "abc_files").glob("*.abc"))


def make_roundtrip_abc_text() -> str:
    return "\n".join(
        [
            "X:1",
            "T:Roundtrip",
            "M:4/4",
            "L:1/4",
            "Q:1/4=120",
            "K:C",
            "C D E F|",
            "",
        ]
    )


def _read_vlq(data: bytes, offset: int) -> tuple[int, int]:
    val = 0
    while True:
        byte = data[offset]
        offset += 1
        val = (val << 7) | (byte & 0x7F)
        if not (byte & 0x80):
            return val, offset


def parse_midi_note_ons(midi_bytes: bytes) -> list[tuple[int, int]]:
    """Minimal SMF parser returning (pitch, velocity) for every NoteOn with vel > 0."""
    assert _bridge._complete_midi(midi_bytes)
    track_count = int.from_bytes(midi_bytes[10:12], "big")
    offset = 14
    notes: list[tuple[int, int]] = []
    for _ in range(track_count):
        assert midi_bytes[offset : offset + 4] == b"MTrk"
        size = int.from_bytes(midi_bytes[offset + 4 : offset + 8], "big")
        end = offset + 8 + size
        pos = offset + 8
        running_status = 0
        while pos < end:
            _, pos = _read_vlq(midi_bytes, pos)
            status = midi_bytes[pos]
            if status & 0x80:
                pos += 1
                if status < 0xF0:
                    running_status = status
            else:
                status = running_status
            if status == 0xFF:
                pos += 1  # meta type
                mlen, pos = _read_vlq(midi_bytes, pos)
                pos += mlen
            elif status in (0xF0, 0xF7):
                slen, pos = _read_vlq(midi_bytes, pos)
                pos += slen
            else:
                kind = status & 0xF0
                if kind in (0xC0, 0xD0):
                    pos += 1
                else:
                    d1 = midi_bytes[pos]
                    d2 = midi_bytes[pos + 1]
                    pos += 2
                    if kind == 0x90 and d2 > 0:
                        notes.append((d1, d2))
        offset = end
    return notes


def note_pitches(midi_bytes: bytes) -> list[int]:
    return [pitch for pitch, _vel in parse_midi_note_ons(midi_bytes)]


def note_velocities(midi_bytes: bytes) -> list[int]:
    return [vel for _pitch, vel in parse_midi_note_ons(midi_bytes)]


def make_empty_midi() -> bytes:
    header = b"MThd\x00\x00\x00\x06\x00\x01\x00\x01\x01\xe0"
    track = b"MTrk\x00\x00\x00\x04\x00\xff\x2f\x00"
    return header + track


def make_memfs_response(flags: int, exit_code: int, payload: bytes) -> bytes:
    return (
        struct.pack(
            ">IIIiI",
            _bridge._RESP_MAGIC,
            _bridge._PROTO_VERSION,
            flags,
            exit_code,
            len(payload),
        )
        + payload
    )


# ---------------------------------------------------------------------------
# Basic round-trip & bundled fixture tests
# ---------------------------------------------------------------------------


def test_abc_midi_roundtrip(capfd: pytest.CaptureFixture[str]) -> None:
    midi_bytes, abc_warnings = abc_to_midi(make_roundtrip_abc_text())
    assert abc_warnings == []
    assert note_pitches(midi_bytes) == [60, 62, 64, 65]

    abc_out, midi_warnings = midi_to_abc(midi_bytes)
    assert midi_warnings == []
    assert abc_out.startswith("X: 1\n")
    assert "calling midi2abc" not in abc_out
    assert "@memfs" not in abc_out
    assert not any(line.startswith("T:") for line in abc_out.splitlines())

    reloaded_midi, reload_warnings = abc_to_midi(abc_out)
    assert reload_warnings == []
    assert note_pitches(reloaded_midi) == [60, 62, 64, 65]
    assert capfd.readouterr() == ("", "")


def test_midi_to_abc_explicit_title() -> None:
    midi_bytes, _ = abc_to_midi(make_roundtrip_abc_text())
    abc_out, midi_warnings = midi_to_abc(midi_bytes, title="My Melody - 1")
    assert midi_warnings == []
    lines = abc_out.splitlines()
    assert lines[0] == "X: 1"
    assert lines[1] == "T: My Melody - 1"
    assert "from @memfs" not in abc_out


@pytest.mark.parametrize("bad_title", ["a\nb", "a\rb", "a\x00b"])
def test_midi_to_abc_rejects_invalid_title_chars(bad_title: str) -> None:
    midi_bytes, _ = abc_to_midi(make_roundtrip_abc_text())
    with pytest.raises(ValueError, match="title"):
        midi_to_abc(midi_bytes, title=bad_title)


def test_midi_to_abc_rejects_empty_midi(capfd: pytest.CaptureFixture[str]) -> None:
    with pytest.raises(RuntimeError, match="MIDI file has no notes"):
        midi_to_abc(make_empty_midi())
    assert capfd.readouterr() == ("", "")


@pytest.mark.parametrize("abc_path", ABC_PATHS, ids=lambda p: p.name)
def test_repo_abc_fixtures(abc_path: Path) -> None:
    midi_bytes, _ = abc_to_midi(abc_path.read_text(encoding="utf-8"))
    assert len(parse_midi_note_ons(midi_bytes)) > 0


def test_issue78_midi_fixture() -> None:
    midi_path = TESTCASES_PATH / "issue78_dump_abc.mid"
    if not midi_path.exists():
        pytest.skip("issue78_dump_abc.mid fixture not present")
    abc_out, _ = midi_to_abc(midi_path.read_bytes())
    assert abc_out.startswith("X: 1\n")
    reloaded, _ = abc_to_midi(abc_out)
    assert len(parse_midi_note_ons(reloaded)) > 0


# ---------------------------------------------------------------------------
# Tune X: selection & isolation
# ---------------------------------------------------------------------------


def test_tune_selection_and_validation() -> None:
    first = make_roundtrip_abc_text().replace("X:1", "X:42")
    second = first.replace("X:42", "X:7").replace("C D E F|", "G G G G|")
    third = first.replace("X:42", "X:0").replace("C D E F|", "A A A A|")
    book = "\n".join((first, second, third))

    assert note_pitches(abc_to_midi(book)[0]) == [60, 62, 64, 65]
    assert note_pitches(abc_to_midi(book, tune=7)[0]) == [67] * 4
    assert note_pitches(abc_to_midi(book, tune=0)[0]) == [69] * 4

    class CustomIndex:
        def __index__(self) -> int:
            return 7

    assert note_pitches(abc_to_midi(book, tune=CustomIndex())[0]) == [67] * 4  # type: ignore[arg-type]

    with pytest.raises(ValueError, match="X:99"):
        abc_to_midi(book, tune=99)
    with pytest.raises(ValueError, match="X:-1"):
        abc_to_midi(book, tune=-1)
    with pytest.raises(ValueError, match="X:0"):
        abc_to_midi(first, tune=0)

    for bad_tune in (True, False, 1.0, "1"):
        with pytest.raises(TypeError, match="tune"):
            abc_to_midi(book, tune=bad_tune)  # type: ignore[arg-type]


def test_tune_zero_skips_broken_tune_and_keeps_macros() -> None:
    broken = "X:1\n%%MIDI drumon\nK:C\nC|\n\n"
    selected = "X:0\nM:1/4\nL:1/4\nK:C\nA|\n"
    midi_bytes, _ = abc_to_midi(broken + selected, tune=0)
    assert note_pitches(midi_bytes) == [69]

    first = "X:1\nK:C\nC|\n\n"
    definitions = (
        "%%MidiOff\n%%MIDIdef higher transpose 3\n%%MidiOn\n"
        "%%MIDIdef higher transpose 2\n"
    )
    body = "X:{ref}\nM:4/4\nL:1/4\nK:C\n%%MIDIx higher\nC D E F|\n"
    for ref in (7, 0):
        midi_bytes, _ = abc_to_midi(
            first + definitions + body.format(ref=ref), tune=ref
        )
        assert note_pitches(midi_bytes) == [62, 64, 66, 67]


@pytest.mark.parametrize("markers", ["%%begintext %%endtext", "%%endtext %%begintext"])
def test_tune_zero_ignores_text_blocks(markers: str) -> None:
    text = (
        "%%begintext\nX:0\n%%endtext\n"
        "X:1\nM:1/4\nL:1/4\nK:C\nC|\n\n"
        "X:0\nM:1/4\nL:1/4\nK:C\nA|\n"
    )
    assert note_pitches(abc_to_midi(text, tune=0)[0]) == [69]

    same_line = f"%%begintext\n% {markers}\nX:0\nM:1/4\nL:1/4\nK:C\nA|\n"
    assert note_pitches(abc_to_midi(same_line, tune=0)[0]) == [69]


def test_tune_reference_truncation_boundary() -> None:
    with pytest.raises(ValueError, match="X:214748363"):
        abc_to_midi("X:2147483639\nK:C\nC|\n", tune=214748363)

    text = "X:214748363\nK:C\nA|\n\nX:2147483639\nK:C\nC|\n"
    midi_bytes, diag = abc_to_midi(text, tune=214748363)
    assert note_pitches(midi_bytes) == [69]
    assert any("Number too big" in line for line in diag)


# ---------------------------------------------------------------------------
# Strict base_dir=None isolation vs base_dir direct relative packing
# ---------------------------------------------------------------------------


def test_base_dir_none_has_zero_host_filesystem_access(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    monkeypatch.chdir(tmp_path)
    (tmp_path / "secret.abc").write_text("C D\n", encoding="utf-8")
    (tmp_path / "stress.txt").write_text(
        "4\n95 1\n80 1\n85 1\n80 1\n95 1\n", encoding="utf-8"
    )

    # Even though secret.abc is in cwd, base_dir=None must deny opening it.
    abc_with_inc = make_roundtrip_abc_text().replace(
        "C D E F|", "%%abc-include secret.abc\nE F|"
    )
    midi_bytes, diag = abc_to_midi(abc_with_inc, base_dir=None)
    assert note_pitches(midi_bytes) == [64, 65]
    assert any("Failed to open include file" in line for line in diag)

    # Pure include with no tune in main text fails when base_dir=None.
    with pytest.raises(ParseError, match="Failed to open include file"):
        abc_to_midi("%%abc-include secret.abc\n", base_dir=None)

    # ptstress file in cwd must also be denied when base_dir=None.
    abc_with_stress = make_roundtrip_abc_text().replace(
        "C D E F|", "%%MIDI ptstress stress.txt\nC D E F|"
    )
    _, stress_diag = abc_to_midi(abc_with_stress, base_dir=None)
    assert any("Failed to open file" in line for line in stress_diag)

    # Adversarial self-include of the internal primary virtual file is also denied.
    self_inc = make_roundtrip_abc_text().replace(
        "C D E F|", f"%%abc-include {_bridge._MAIN_ABC_NAME}\nE F|"
    )
    midi_self, self_diag = abc_to_midi(self_inc, base_dir=None)
    assert note_pitches(midi_self) == [64, 65]
    assert any("Failed to open include file" in line for line in self_diag)


@pytest.mark.parametrize("newline", ["\n", "\r\n", "\r"], ids=["lf", "crlf", "cr"])
def test_include_inside_base_dir_all_line_endings(tmp_path: Path, newline: str) -> None:
    sub = tmp_path / "parts"
    sub.mkdir()
    (sub / "notes.abc").write_bytes(f"C D{newline}".encode())
    abc = make_roundtrip_abc_text().replace(
        "C D E F|", "%%abc-include parts/notes.abc\nE F|"
    )
    midi_bytes, diag = abc_to_midi(abc.replace("\n", newline), base_dir=tmp_path)
    assert diag == []
    assert note_pitches(midi_bytes) == [60, 62, 64, 65]


@pytest.mark.parametrize("ending", ["", "\n"])
@pytest.mark.parametrize("tune", [0, 7])
def test_include_on_final_line_and_leading_zero_tune(
    tmp_path: Path, ending: str, tune: int
) -> None:
    ref = "000" if tune == 0 else str(tune)
    (tmp_path / "tune.abc").write_bytes(
        f"X:{ref}\rM:1/4\rL:1/4\rK:C\rA|".encode("ascii")
    )
    abc = f"X:1\nK:C\nC|\n\n%%abc-include tune.abc{ending}"
    midi_bytes, _ = abc_to_midi(abc, tune=tune, base_dir=tmp_path)
    assert note_pitches(midi_bytes) == [69]


def test_direct_only_include_does_not_pack_nested_include(tmp_path: Path) -> None:
    (tmp_path / "inner.abc").write_text("C D\n", encoding="utf-8")
    (tmp_path / "outer.abc").write_text(
        "%%abc-include inner.abc\nE F|\n", encoding="utf-8"
    )
    abc = make_roundtrip_abc_text().replace("C D E F|", "%%abc-include outer.abc")
    midi_bytes, diag = abc_to_midi(abc, base_dir=tmp_path)
    # Only E F from outer.abc is played; inner.abc is NOT packed.
    assert note_pitches(midi_bytes) == [64, 65]
    assert any("inner.abc" in line for line in diag)


@pytest.mark.skipif(
    sys.platform == "win32",
    reason="abc2midi reads uninitialized stress velocities on Windows",
)
@pytest.mark.parametrize(
    "music",
    [
        "%%MIDI ptstress stress.txt\nC D E F|",
        "I:MIDI ptstress stress.txt\nC D E F|",
        "I:\tMIDI ptstress stress.txt\nC D E F|",
        "C [I:MIDI ptstress stress.txt] D E F|",
        "%%MIDIdef pat ptstress stress.txt\n%%MIDIx pat\nC D E F|",
    ],
)
def test_ptstress_inside_base_dir(tmp_path: Path, music: str) -> None:
    (tmp_path / "stress.txt").write_text("4\n95 1\n80 1\n85 1\n80 1\n95 1\n")
    abc = make_roundtrip_abc_text().replace("C D E F|", music)
    midi_bytes, diag = abc_to_midi(abc, base_dir=tmp_path)
    assert diag == []
    assert note_pitches(midi_bytes) == [60, 62, 64, 65]


def test_ptstress_inline_numeric_pattern_allowed_with_base_dir(tmp_path: Path) -> None:
    abc = make_roundtrip_abc_text().replace(
        "C D E F|", "%%MIDI ptstress 4 95 1 80 1 85 1 80 1\nC D E F|"
    )
    midi_bytes, _ = abc_to_midi(abc, base_dir=tmp_path)
    assert note_pitches(midi_bytes) == [60, 62, 64, 65]


@pytest.mark.parametrize(
    "bad_path",
    [
        "../outside.abc",
        "sub/../../outside.abc",
        "/etc/passwd",
        "\\Windows\\win.ini",
        "C:secret.abc",
        "C:\\secret.abc",
        "\\\\server\\share\\secret.abc",
        "//server/share/secret.abc",
    ],
)
def test_traversal_and_absolute_paths_rejected_in_base_dir(
    tmp_path: Path, bad_path: str
) -> None:
    base = tmp_path / "sandbox"
    base.mkdir()
    (tmp_path / "outside.abc").write_text("C D\n", encoding="utf-8")

    abc_inc = make_roundtrip_abc_text().replace(
        "C D E F|", f"%%abc-include {bad_path}\nE F|"
    )
    with pytest.raises(ValueError, match="Forbidden"):
        abc_to_midi(abc_inc, base_dir=base)

    abc_stress = make_roundtrip_abc_text().replace(
        "C D E F|", f"%%MIDI ptstress {bad_path}\nC D E F|"
    )
    with pytest.raises(ValueError, match="Forbidden"):
        abc_to_midi(abc_stress, base_dir=base)


@pytest.mark.skipif(not hasattr(os, "symlink"), reason="requires symlink support")
def test_symlink_escape_rejected_and_internal_symlink_allowed(tmp_path: Path) -> None:
    base = tmp_path / "sandbox"
    base.mkdir()
    outside = tmp_path / "outside.abc"
    outside.write_text("C D\n", encoding="utf-8")
    escape_link = base / "escape.abc"
    escape_link.symlink_to(outside)

    abc_escape = make_roundtrip_abc_text().replace(
        "C D E F|", "%%abc-include escape.abc\nE F|"
    )
    with pytest.raises(ValueError, match="escapes base_dir"):
        abc_to_midi(abc_escape, base_dir=base)

    abc_stress_escape = make_roundtrip_abc_text().replace(
        "C D E F|", "%%MIDI ptstress escape.abc\nC D E F|"
    )
    with pytest.raises(ValueError, match="escapes base_dir"):
        abc_to_midi(abc_stress_escape, base_dir=base)

    # A symlink staying strictly inside base_dir is allowed.
    inside = base / "inside.abc"
    inside.write_text("C D\n", encoding="utf-8")
    ok_link = base / "ok.abc"
    ok_link.symlink_to(inside)
    abc_ok = make_roundtrip_abc_text().replace("C D E F|", "%%abc-include ok.abc\nE F|")
    midi_bytes, diag = abc_to_midi(abc_ok, base_dir=base)
    assert diag == []
    assert note_pitches(midi_bytes) == [60, 62, 64, 65]


@pytest.mark.skipif(not hasattr(os, "mkfifo"), reason="requires POSIX FIFO")
def test_non_regular_files_rejected_without_blocking(tmp_path: Path) -> None:
    fifo = tmp_path / "pipe.abc"
    os.mkfifo(fifo)
    subdir = tmp_path / "dir.abc"
    subdir.mkdir()

    for target in ("pipe.abc", "dir.abc"):
        abc = make_roundtrip_abc_text().replace(
            "C D E F|", f"%%abc-include {target}\nE F|"
        )
        with pytest.raises(ValueError, match="regular file"):
            abc_to_midi(abc, base_dir=tmp_path)


# ---------------------------------------------------------------------------
# Strict exit(1) completeness gate, warnings, and failure handling
# ---------------------------------------------------------------------------


def test_exit_1_valid_recovery_returns_diagnostics_for_warning(
    capfd: pytest.CaptureFixture[str],
) -> None:
    invalid_path = TESTCASES_PATH / "abc_invalid" / "rising_sun_stray_coda.abc"
    if invalid_path.exists():
        abc = invalid_path.read_text(encoding="utf-8")
    else:
        abc = "X:1\nM:4/4\nL:1/4\nK:C\nC D @ E F|\n"

    midi_bytes, diag = abc_to_midi(abc)
    assert len(parse_midi_note_ons(midi_bytes)) > 0
    assert len(diag) > 0

    # Verify ABCConversionWarning is a UserWarning subclass for callers.
    assert issubclass(ABCConversionWarning, UserWarning)
    with pytest.warns(ABCConversionWarning):
        warnings.warn("\n".join(diag), ABCConversionWarning, stacklevel=1)
    assert capfd.readouterr() == ("", "")


@pytest.mark.parametrize(
    ("abc", "diagnostic"),
    [
        ("X:1\nT:Missing key\nC|\n", "No valid K: field"),
        ("X:1\n%%MIDI drumon\nK:C\nC|\n", "drumon must occur after"),
    ],
)
def test_fatal_abc_errors_raise_parse_error(
    abc: str, diagnostic: str, capfd: pytest.CaptureFixture[str]
) -> None:
    assert issubclass(ParseError, ValueError)
    with pytest.raises(ParseError, match=diagnostic):
        abc_to_midi(abc)
    assert capfd.readouterr() == ("", "")


def test_exit_1_unclosed_output_is_rejected_even_with_valid_midi(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    valid_midi, _ = abc_to_midi(make_roundtrip_abc_text())
    # OUTPUT_OPENED set, OUTPUT_CLOSED NOT set!
    frame = make_memfs_response(_bridge._FLAG_OUTPUT_OPENED, 1, valid_midi)

    def fake_run(cmd, **kwargs):
        return subprocess.CompletedProcess(cmd, 1, frame, b"fatal write error\n")

    monkeypatch.setattr(_bridge.subprocess, "run", fake_run)
    with pytest.raises(ParseError, match="incomplete MIDI output"):
        abc_to_midi(make_roundtrip_abc_text())


def test_exit_1_truncated_midi_is_rejected_even_when_closed(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    valid_midi, _ = abc_to_midi(make_roundtrip_abc_text())
    corrupted = bytearray(valid_midi)
    corrupted[18:22] = b"\x00\x00\x00\x00"  # unpatched MTrk length
    flags = _bridge._FLAG_OUTPUT_OPENED | _bridge._FLAG_OUTPUT_CLOSED
    frame = make_memfs_response(flags, 1, bytes(corrupted[:-4]))

    def fake_run(cmd, **kwargs):
        return subprocess.CompletedProcess(cmd, 1, frame, b"truncated track\n")

    monkeypatch.setattr(_bridge.subprocess, "run", fake_run)
    with pytest.raises(ParseError, match="incomplete MIDI output"):
        abc_to_midi(make_roundtrip_abc_text())


def test_output_truncated_flag_and_signal_crash_raise_runtime_error(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    flags = (
        _bridge._FLAG_OUTPUT_OPENED
        | _bridge._FLAG_OUTPUT_CLOSED
        | _bridge._FLAG_OUTPUT_TRUNCATED
    )
    frame = make_memfs_response(flags, 0, b"")

    def fake_truncated(cmd, **kwargs):
        return subprocess.CompletedProcess(cmd, 0, frame, b"")

    monkeypatch.setattr(_bridge.subprocess, "run", fake_truncated)
    with pytest.raises(RuntimeError, match="exceeded output byte limit"):
        abc_to_midi(make_roundtrip_abc_text())

    def fake_signal(cmd, **kwargs):
        return subprocess.CompletedProcess(cmd, -9, b"", b"killed")

    monkeypatch.setattr(_bridge.subprocess, "run", fake_signal)
    with pytest.raises(RuntimeError, match="failed"):
        abc_to_midi(make_roundtrip_abc_text())


def test_timeout_validation_and_expiration(monkeypatch: pytest.MonkeyPatch) -> None:
    for bad in (0, -1.0, float("nan"), float("inf")):
        with pytest.raises(ValueError, match="timeout"):
            abc_to_midi(make_roundtrip_abc_text(), timeout=bad)
    for bad_type in (True, "5"):
        with pytest.raises(TypeError, match="timeout"):
            abc_to_midi(make_roundtrip_abc_text(), timeout=bad_type)  # type: ignore[arg-type]

    def fake_timeout(cmd, **kwargs):
        raise subprocess.TimeoutExpired(cmd=cmd, timeout=kwargs["timeout"])

    monkeypatch.setattr(_bridge.subprocess, "run", fake_timeout)
    with pytest.raises(RuntimeError, match="timed out"):
        abc_to_midi(make_roundtrip_abc_text(), timeout=0.05)


# ---------------------------------------------------------------------------
# Zero /tmp creation & multi-thread stress tests
# ---------------------------------------------------------------------------


def test_zero_temp_files_and_zero_cwd_artifacts(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    # Point all temp env vars to an isolated empty directory AND switch cwd
    # to a clean directory; neither may receive any file.
    isolated_tmp = tmp_path / "empty_tmp"
    isolated_tmp.mkdir()
    clean_cwd = tmp_path / "clean_cwd"
    clean_cwd.mkdir()

    monkeypatch.setenv("TMPDIR", str(isolated_tmp))
    monkeypatch.setenv("TMP", str(isolated_tmp))
    monkeypatch.setenv("TEMP", str(isolated_tmp))
    monkeypatch.chdir(clean_cwd)

    abc = make_roundtrip_abc_text()
    midi_bytes, _ = abc_to_midi(abc)
    abc_out, _ = midi_to_abc(midi_bytes)
    assert abc_out.startswith("X: 1\n")

    assert list(isolated_tmp.iterdir()) == []
    assert list(clean_cwd.iterdir()) == []

    # Even with an unwritable / nonexistent TMPDIR, conversion still succeeds!
    monkeypatch.setenv("TMPDIR", str(tmp_path / "does_not_exist"))
    monkeypatch.setenv("TMP", str(tmp_path / "does_not_exist"))
    monkeypatch.setenv("TEMP", str(tmp_path / "does_not_exist"))
    midi_bytes2, _ = abc_to_midi(abc)
    abc_out2, _ = midi_to_abc(midi_bytes2)
    assert note_pitches(midi_bytes2) == [60, 62, 64, 65]
    assert abc_out2.startswith("X: 1\n")


def test_multithread_stress() -> None:
    abc = make_roundtrip_abc_text()
    base_midi, _ = abc_to_midi(abc)

    def worker(i: int) -> tuple[list[int], bool]:
        m, w1 = abc_to_midi(abc)
        assert w1 == []
        a, w2 = midi_to_abc(base_midi, title=f"Thread {i}")
        assert w2 == []
        return note_pitches(m), f"T: Thread {i}\n" in a

    with ThreadPoolExecutor(max_workers=8) as pool:
        results = list(pool.map(worker, range(32)))

    assert all(
        pitches == [60, 62, 64, 65] and has_title for pitches, has_title in results
    )


def test_package_metadata_and_py_typed() -> None:
    assert symusic_abc.__version__ == "0.1.0"
    pkg_dir = Path(symusic_abc.__file__).resolve().parent
    assert (pkg_dir / "py.typed").is_file()
