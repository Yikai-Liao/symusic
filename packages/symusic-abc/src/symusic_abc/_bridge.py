"""Zero-temp-file memfs pipe bridge over bundled abc2midi and midi2abc binaries."""

from __future__ import annotations

import math
import operator
import os
import re
import stat
import struct
import subprocess
from pathlib import Path

DEFAULT_TIMEOUT: float = 30.0

_REQ_MAGIC = 0x534D4653  # "SMFS"
_RESP_MAGIC = 0x534D464F  # "SMFO"
_PROTO_VERSION = 1

_FLAG_OUTPUT_OPENED = 1 << 0
_FLAG_OUTPUT_CLOSED = 1 << 1
_FLAG_OUTPUT_TRUNCATED = 1 << 2
_FLAG_STDERR_TRUNCATED = 1 << 3

_MAX_FILES = 256
_MAX_NAME_LEN = 255
_MAX_INPUT_BYTES = 64 * 1024 * 1024  # 64 MiB

_MAIN_ABC_NAME = "@memfs/input.abc"
_MAIN_MIDI_NAME = "@memfs/input.mid"
_OUTPUT_MIDI_NAME = "output.mid"
_OUTPUT_ABC_NAME = "output.abc"

_BIN = Path(__file__).resolve().parent / "bin"
_EXE_SUFFIX = ".exe" if os.name == "nt" else ""
_ABC2MIDI = _BIN / f"abc2midi{_EXE_SUFFIX}"
_MIDI2ABC = _BIN / f"midi2abc{_EXE_SUFFIX}"

# readnumf in parseabc.c stops consuming digits once it reaches this value.
_REFERENCE_TRUNCATION_THRESHOLD = 214_748_363
_MAX_REFERENCE = (_REFERENCE_TRUNCATION_THRESHOLD - 1) * 10 + 9

# parseabc.c reads a single whitespace-delimited path of up to 79 bytes.
_INCLUDE = re.compile(rb"(?:^|(?<=[\r\n]))%%abc-include[ \t\v\f]*(\S+)")
_STRESS = re.compile(
    rb"(?P<prefix>"
    rb"(?:(?:^|(?<=[\r\n]))[ \t]*(?P<instruction>I[ \t]*:[ \t]*MIDI)[ \t]+"
    rb"|%%MIDI[ \t]+"
    # readaln stops at whitespace or after 30 bytes of the macro name.
    rb"|%%MIDIdef(?![A-Za-z])[ \t]*(?:[^\s\x00]{1,29}[ \t]+|[^\s\x00]{30}[ \t]*)"
    rb"|(?P<inline>\[I:)[ \t]*MIDI[ \t]+)"
    rb"ptstress[ \t]+)"
    # parsemusic cuts the line at the first percent sign before parsing inline fields.
    rb"(?P<argument>(?(inline)[^\]%\r\n]+(?=\])|[^\r\n]+))"
    # Skip other fields, music annotations, and comments that can contain literal [I: text.
    rb"|(?:^|(?<=[\r\n]))[ \t]*[A-Za-z+][ \t]*:[^\r\n]*"
    rb'|"[^"%\r\n]*"?'
    rb"|\[[A-Za-z]:[^\]%\r\n]*"
    rb"|%[^\r\n]*"
)

# parseabc.c accepts spaces and tabs before and around the field delimiter.
_TUNE_LINE = re.compile(
    rb"(?:^|(?<=[\r\n]))(?:"
    rb"[ \t]*X[ \t]*:(?![:|])[ \t]*(?P<reference>[0-9]*)"
    rb"|(?P<midi_definition>[ \t]*%%MIDIdef(?![A-Za-z]))"
    rb"|(?i:%%MidiOff|%%MidiOn)|%%(?:begin|end)ps(?=[\r\n]|$)"
    rb"|[^\r\n]*?%%(?:begin|end)text)[^\r\n]*"
)
_INCLUDE_LINE = re.compile(_INCLUDE.pattern + rb"[^\r\n]*(?:\r\n|\n\r|\r|\n|$)")
_DRIVE_PREFIX = re.compile(r"^[A-Za-z]:")


class ParseError(ValueError):
    """Malformed or incomplete ABC/MIDI converter input or output."""


class ABCConversionWarning(UserWarning):
    """Diagnostics from an ABC converter that produced a usable result."""


def _validate_timeout(timeout: float | None) -> float | None:
    if timeout is None:
        return None
    if isinstance(timeout, bool) or not isinstance(timeout, (int, float)):
        msg = "timeout must be a positive finite number or None"
        raise TypeError(msg)
    val = float(timeout)
    if not math.isfinite(val) or val <= 0.0:
        msg = "timeout must be a positive finite number or None"
        raise ValueError(msg)
    return val


def _validate_tune(tune: int | None) -> int | None:
    if tune is None:
        return None
    if isinstance(tune, bool):
        msg = "tune must be an integer or None"
        raise TypeError(msg)
    try:
        idx = operator.index(tune)
    except TypeError as exc:
        msg = "tune must be an integer or None"
        raise TypeError(msg) from exc
    if not 0 <= idx <= _MAX_REFERENCE:
        msg = f"ABC tune X:{idx} was not found"
        raise ValueError(msg)
    return idx


def _complete_midi(data: bytes) -> bool:
    """Verify full SMF envelope: MThd, every declared MTrk ending with EOT, no trailing bytes."""
    if len(data) < 14 or not data.startswith(b"MThd\x00\x00\x00\x06"):
        return False
    track_count = int.from_bytes(data[10:12], "big")
    offset = 14
    for _ in range(track_count):
        if data[offset : offset + 4] != b"MTrk":
            return False
        size = int.from_bytes(data[offset + 4 : offset + 8], "big")
        offset += 8 + size
        if (
            size < 4
            or offset > len(data)
            or data[offset - 3 : offset] != b"\xff\x2f\x00"
        ):
            return False
    return track_count > 0 and offset == len(data)


def _encode_memfs_request(files: list[tuple[str, bytes]]) -> bytes:
    if len(files) > _MAX_FILES:
        msg = f"too many virtual input files ({len(files)} > {_MAX_FILES})"
        raise ValueError(msg)
    total_bytes = 0
    chunks: list[bytes] = [
        struct.pack(">III", _REQ_MAGIC, _PROTO_VERSION, len(files))
    ]
    for name, payload in files:
        name_bytes = name.encode("utf-8")
        if not name_bytes or len(name_bytes) > _MAX_NAME_LEN or b"\x00" in name_bytes:
            msg = f"invalid virtual file name: {name!r}"
            raise ValueError(msg)
        total_bytes += len(payload)
        if total_bytes > _MAX_INPUT_BYTES:
            msg = f"total virtual input exceeds limit ({_MAX_INPUT_BYTES} bytes)"
            raise ValueError(msg)
        chunks.append(struct.pack(">II", len(name_bytes), len(payload)))
        chunks.append(name_bytes)
        chunks.append(payload)
    return b"".join(chunks)


def _decode_memfs_response(
    stdout: bytes,
) -> tuple[int, int, bytes] | None:
    """Return (flags, exit_code, payload) or None if the response frame is invalid."""
    if len(stdout) < 20:
        return None
    magic, version, flags, exit_code, payload_len = struct.unpack(
        ">IIIiI", stdout[:20]
    )
    if magic != _RESP_MAGIC or version != _PROTO_VERSION:
        return None
    if len(stdout) != 20 + payload_len:
        return None
    return flags, exit_code, stdout[20:]


def _decode_diagnostics(stderr: bytes) -> list[str]:
    text = stderr.replace(b"\r\n", b"\n").decode("utf-8", errors="replace")
    return [line.strip() for line in text.splitlines() if line.strip()]


def _format_error(tool: str, reason: str, returncode: int, stderr: bytes) -> str:
    msg = f"{tool} {reason} (exit status {returncode})"
    lines = _decode_diagnostics(stderr)
    if lines:
        msg += "\n" + "\n".join(lines)
    return msg


def _is_forbidden_relative_target(raw_target: str) -> bool:
    if not raw_target or "\x00" in raw_target:
        return True
    if raw_target.startswith(("/", "\\")):
        return True
    if _DRIVE_PREFIX.match(raw_target):
        return True
    parts = re.split(r"[/\\]+", raw_target)
    return any(part == ".." for part in parts)


def _resolve_in_base_dir(
    raw_bytes: bytes,
    resolved_base: Path,
    *,
    kind: str,
) -> Path | None:
    """Validate and resolve a direct relative reference inside resolved_base.

    Raises ValueError on forbidden paths (traversal, absolute, drive/UNC, symlink
    escape, or non-regular file). Returns None if the target is a valid relative
    path that simply does not exist on disk (or an inline ptstress parameter).
    """
    try:
        target = raw_bytes.decode("utf-8")
    except UnicodeDecodeError as exc:
        msg = f"Invalid UTF-8 in {kind} path"
        raise ValueError(msg) from exc

    if _is_forbidden_relative_target(target):
        msg = f"Forbidden {kind} path outside base_dir: {target!r}"
        raise ValueError(msg)

    parts = [part for part in re.split(r"[/\\]+", target) if part and part != "."]
    if not parts:
        msg = f"Forbidden {kind} path outside base_dir: {target!r}"
        raise ValueError(msg)

    candidate = resolved_base.joinpath(*parts)
    try:
        resolved = candidate.resolve(strict=False)
    except (OSError, RuntimeError, ValueError) as exc:
        msg = f"Forbidden {kind} path outside base_dir: {target!r}"
        raise ValueError(msg) from exc

    if not resolved.is_relative_to(resolved_base):
        msg = f"Forbidden {kind} path escapes base_dir: {target!r}"
        raise ValueError(msg)

    try:
        st = os.stat(resolved)  # noqa: PTH116
    except FileNotFoundError:
        return None
    except OSError as exc:
        msg = f"Cannot inspect {kind} file {target!r}: {exc}"
        raise ValueError(msg) from exc

    if not stat.S_ISREG(st.st_mode):
        msg = f"Auxiliary {kind} path must be a regular file: {target!r}"
        raise ValueError(msg)
    return resolved


def _pack_direct_references(
    data: bytes,
    base_dir: Path,
) -> tuple[bytes, dict[bytes, bytes], dict[str, bytes]]:
    """Pack direct %%abc-include and ptstress references strictly inside base_dir.

    Returns (rewritten_main_data, include_name_to_bytes, auxiliary_virtual_files).
    Direct references only: directives inside included files are not packed.
    """
    resolved_base = base_dir.resolve(strict=True)
    if not resolved_base.is_dir():
        msg = f"base_dir is not a directory: {base_dir}"
        raise NotADirectoryError(msg)

    includes_map: dict[bytes, bytes] = {}
    stress_map: dict[bytes, bytes] = {}
    include_contents: dict[bytes, bytes] = {}
    aux_files: dict[str, bytes] = {}
    total_bytes = len(data)

    def read_bounded(path: Path) -> bytes:
        nonlocal total_bytes
        st = path.stat()
        if not stat.S_ISREG(st.st_mode):
            msg = f"Auxiliary path must be a regular file: {path}"
            raise ValueError(msg)
        if len(aux_files) + 1 >= _MAX_FILES:
            msg = f"too many auxiliary files (limit {_MAX_FILES - 1})"
            raise ValueError(msg)
        if total_bytes + st.st_size > _MAX_INPUT_BYTES:
            msg = f"total virtual input exceeds limit ({_MAX_INPUT_BYTES} bytes)"
            raise ValueError(msg)
        content = path.read_bytes()
        total_bytes += len(content)
        if total_bytes > _MAX_INPUT_BYTES:
            msg = f"total virtual input exceeds limit ({_MAX_INPUT_BYTES} bytes)"
            raise ValueError(msg)
        return content

    def pack_stress(match: re.Match[bytes]) -> bytes:
        original = match["argument"]
        if original is None:
            return match[0]
        comment = b""
        if match["instruction"]:
            # parsefield in parseabc.c splits I: fields at the first percent sign.
            original, separator, suffix = original.partition(b"%")
            comment = separator + suffix
        stripped = original.strip()
        if not stripped:
            return match[0]
        if stripped not in stress_map:
            resolved = _resolve_in_base_dir(stripped, resolved_base, kind="ptstress")
            if resolved is None:
                return match[0]
            content = read_bounded(resolved)
            vname = f"stress-{len(stress_map)}.txt"
            vname_bytes = vname.encode("ascii")
            aux_files[vname] = content
            stress_map[stripped] = vname_bytes
        return match["prefix"] + stress_map[stripped] + comment

    def pack_include(match: re.Match[bytes]) -> bytes:
        original = match[1][:79]
        if original not in includes_map:
            resolved = _resolve_in_base_dir(
                original, resolved_base, kind="%%abc-include"
            )
            if resolved is None:
                return match[0]
            content = read_bounded(resolved)
            # Normalize include line endings and guarantee a trailing LF so
            # parseabc.c clears its line buffer before EOF returns to the parent.
            content = re.sub(rb"\r\n|\n\r|\r", b"\n", content)
            if content and not content.endswith(b"\n"):
                content += b"\n"
            vname = f"include-{len(includes_map)}.abc"
            vname_bytes = vname.encode("ascii")
            aux_files[vname] = content
            include_contents[vname_bytes] = content
            includes_map[original] = vname_bytes
        return b"%%abc-include " + includes_map[original]

    rewritten = _INCLUDE.sub(pack_include, _STRESS.sub(pack_stress, data))
    return rewritten, include_contents, aux_files


def _isolate_tune(
    data: bytes,
    tune: int,
    include_contents: dict[bytes, bytes],
) -> bytes:
    """Isolate one tune by its exact decimal X: reference number in memory."""

    def expand_include(match: re.Match[bytes]) -> bytes:
        content = include_contents.get(match[1])
        if content is None:
            return match[0]
        return content if content.endswith((b"\r", b"\n")) else content + b"\n"

    if include_contents:
        data = _INCLUDE_LINE.sub(expand_include, data)

    reference = str(tune).encode("ascii")
    ignored = False
    first = selected = None
    end = len(data)
    midi_definitions: list[bytes] = []

    for line in _TUNE_LINE.finditer(data):
        content = line[0]
        # Mirror parseabc.c's single ignore_line flag: parseline applies
        # endtext after begintext, then beginps/endps, then MidiOff/MidiOn.
        if b"%%begintext" in content or content == b"%%beginps":
            ignored = True
        if b"%%endtext" in content or content == b"%%endps":
            ignored = False
        if content[:9].lower() == b"%%midioff":
            ignored = True
        if content[:8].lower() == b"%%midion":
            ignored = False
        if ignored:
            continue
        if line["reference"] is not None:
            if first is None:
                first = line.start()
            if selected is not None:
                end = line.start()
                break
            digits = line["reference"]
            if digits and (digits.lstrip(b"0") or b"0") == reference:
                selected = line.start()
        elif (
            line["midi_definition"] is not None
            and first is not None
            and selected is None
        ):
            # abc2midi records these definitions even while skipping an earlier tune.
            midi_definitions.append(content + b"\n")

    if selected is not None:
        return data[:first] + b"".join(midi_definitions) + data[selected:end]
    msg = f"ABC tune X:{tune} was not found"
    raise ValueError(msg)


def _run_memfs_tool(
    executable: Path,
    args: list[str],
    files: list[tuple[str, bytes]],
    timeout: float | None,
) -> subprocess.CompletedProcess[bytes]:
    req_frame = _encode_memfs_request(files)
    cmd = [os.fspath(executable), *args]
    try:
        return subprocess.run(
            cmd,
            input=req_frame,
            capture_output=True,
            timeout=timeout,
            check=False,
        )
    except subprocess.TimeoutExpired as exc:
        msg = f"{executable.stem} timed out after {timeout}s"
        raise RuntimeError(msg) from exc
    except OSError as exc:
        msg = f"failed to execute {executable.stem}: {exc}"
        raise RuntimeError(msg) from exc


def abc_to_midi(
    abc_text: str,
    *,
    tune: int | None = None,
    base_dir: os.PathLike[str] | str | None = None,
    timeout: float | None = DEFAULT_TIMEOUT,
) -> tuple[bytes, list[str]]:
    """Convert ABC notation text to Standard MIDI File bytes via memfs abc2midi.

    Returns ``(midi_bytes, warnings)`` where ``warnings`` lists converter
    diagnostic lines. With ``base_dir=None``, zero host filesystem access is
    performed and all ``%%abc-include`` / ``ptstress`` file opens are denied.
    """
    if not isinstance(abc_text, str):
        msg = "abc_text must be a str"
        raise TypeError(msg)
    validated_tune = _validate_tune(tune)
    validated_timeout = _validate_timeout(timeout)

    resolved_base: Path | None = None
    if base_dir is not None:
        if isinstance(base_dir, bytes):
            msg = "base_dir must be a str or os.PathLike[str], not bytes"
            raise TypeError(msg)
        try:
            fspath = os.fspath(base_dir)
        except TypeError as exc:
            msg = "base_dir must be a str or os.PathLike[str]"
            raise TypeError(msg) from exc
        if not isinstance(fspath, str):
            msg = "base_dir must be a str or os.PathLike[str]"
            raise TypeError(msg)
        resolved_base = Path(fspath)

    data = abc_text.encode("utf-8")
    include_contents: dict[bytes, bytes] = {}
    aux_files: dict[str, bytes] = {}
    if resolved_base is not None:
        data, include_contents, aux_files = _pack_direct_references(data, resolved_base)

    args = [_MAIN_ABC_NAME]
    if validated_tune is not None:
        # abc2midi uses 0 as a sentinel and truncates references >= threshold.
        if 0 < validated_tune < _REFERENCE_TRUNCATION_THRESHOLD:
            args.append(str(validated_tune))
        else:
            data = _isolate_tune(data, validated_tune, include_contents)

    # Normalize line endings to LF so parseabc.c's ftell/fseek across
    # %%abc-include never splits a CRLF pair on any platform.
    data = re.sub(rb"\r\n|\n\r|\r", b"\n", data)
    if _INCLUDE.search(data) and not data.endswith(b"\n"):
        data += b"\n"

    args.extend(["-o", _OUTPUT_MIDI_NAME, "-silent"])
    bundle: list[tuple[str, bytes]] = [(_MAIN_ABC_NAME, data), *aux_files.items()]
    result = _run_memfs_tool(_ABC2MIDI, args, bundle, validated_timeout)

    if result.returncode not in (0, 1):
        raise RuntimeError(
            _format_error("abc2midi", "failed", result.returncode, result.stderr)
        )

    decoded = _decode_memfs_response(result.stdout)
    if decoded is None:
        raise RuntimeError(
            _format_error(
                "abc2midi",
                "returned a malformed memfs frame",
                result.returncode,
                result.stderr,
            )
        )
    flags, _frame_rc, payload = decoded

    if flags & _FLAG_OUTPUT_TRUNCATED:
        raise RuntimeError(
            _format_error(
                "abc2midi",
                "exceeded output byte limit",
                result.returncode,
                result.stderr,
            )
        )

    if not (flags & _FLAG_OUTPUT_OPENED):
        if validated_tune is not None and (
            result.returncode == 0 or b"No tune processed." in result.stderr
        ):
            msg = f"ABC tune X:{validated_tune} was not found"
            diag_lines = _decode_diagnostics(result.stderr)
            if diag_lines:
                msg += "\n" + "\n".join(diag_lines)
            raise ValueError(msg)
        raise ParseError(
            _format_error(
                "abc2midi",
                "did not produce MIDI output",
                result.returncode,
                result.stderr,
            )
        )

    if not (flags & _FLAG_OUTPUT_CLOSED) or not _complete_midi(payload):
        raise ParseError(
            _format_error(
                "abc2midi",
                "produced incomplete MIDI output",
                result.returncode,
                result.stderr,
            )
        )

    warnings_list = _decode_diagnostics(result.stderr)
    if result.returncode == 1 and not warnings_list:
        warnings_list.append("abc2midi exited with status 1")
    return payload, warnings_list


def midi_to_abc(
    midi_bytes: bytes,
    *,
    title: str | None = None,
    timeout: float | None = DEFAULT_TIMEOUT,
) -> tuple[str, list[str]]:
    """Transcribe Standard MIDI File bytes to ABC notation text via memfs midi2abc.

    Returns ``(abc_text, warnings)`` where ``warnings`` lists converter
    diagnostic lines (excluding the routine ``calling midi2abc`` banner).
    """
    if not isinstance(midi_bytes, (bytes, bytearray, memoryview)):
        msg = "midi_bytes must be a bytes-like object"
        raise TypeError(msg)
    raw_midi = bytes(midi_bytes)
    if len(raw_midi) > _MAX_INPUT_BYTES:
        msg = f"midi_bytes exceeds limit ({_MAX_INPUT_BYTES} bytes)"
        raise ValueError(msg)

    if title is not None:
        if not isinstance(title, str):
            msg = "title must be a str or None"
            raise TypeError(msg)
        if any(ch in title for ch in ("\r", "\n", "\x00")):
            msg = "title must not contain newlines or NUL bytes"
            raise ValueError(msg)

    validated_timeout = _validate_timeout(timeout)

    args = [_MAIN_MIDI_NAME, "-o", _OUTPUT_ABC_NAME]
    bundle = [(_MAIN_MIDI_NAME, raw_midi)]
    result = _run_memfs_tool(_MIDI2ABC, args, bundle, validated_timeout)

    if result.returncode != 0:
        raise RuntimeError(
            _format_error("midi2abc", "failed", result.returncode, result.stderr)
        )

    decoded = _decode_memfs_response(result.stdout)
    if decoded is None:
        raise RuntimeError(
            _format_error(
                "midi2abc",
                "returned a malformed memfs frame",
                result.returncode,
                result.stderr,
            )
        )
    flags, _frame_rc, payload = decoded

    if flags & _FLAG_OUTPUT_TRUNCATED:
        raise RuntimeError(
            _format_error(
                "midi2abc",
                "exceeded output byte limit",
                result.returncode,
                result.stderr,
            )
        )

    if not (flags & _FLAG_OUTPUT_CLOSED):
        raise ParseError(
            _format_error(
                "midi2abc",
                "did not close ABC output",
                result.returncode,
                result.stderr,
            )
        )

    try:
        abc_text = payload.replace(b"\r\n", b"\n").decode("utf-8")
    except UnicodeDecodeError as exc:
        raise ParseError(
            _format_error(
                "midi2abc",
                "produced non-UTF-8 ABC output",
                result.returncode,
                result.stderr,
            )
        ) from exc

    header = "X: 1\n"
    if not abc_text.startswith(header):
        raise ParseError(
            _format_error(
                "midi2abc",
                "did not produce an ABC header",
                result.returncode,
                result.stderr,
            )
        )

    body = abc_text[len(header) :]
    body = body.removeprefix(f"T: from {_MAIN_MIDI_NAME}\n")
    abc_text = f"{header}T: {title}\n{body}" if title is not None else header + body

    warnings_list = [
        line
        for line in _decode_diagnostics(result.stderr)
        if line != "calling midi2abc"
    ]
    return abc_text, warnings_list
