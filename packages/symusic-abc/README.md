# symusic-abc

Standalone **GPL-2.0-or-later** ABC notation companion package for [symusic](https://github.com/Yikai-Liao/symusic), wrapping unmodified upstream `abcmidi` (`abc2midi` and `midi2abc`) behind a zero-temp-file in-memory virtual filesystem (`memfs`) over anonymous `stdin`/`stdout` pipes.

## Architecture

- **Zero `/tmp` / `%TEMP%` files:** A compile-time C overlay (`csrc/abcmidi_compat.h`, `csrc/memfs.c`) remaps the 11 stdio calls used by `abcmidi` (`fopen`, `fclose`, `fseek`, `ftell`, `feof`, `getc`, `putc`, `fgets`, `fscanf`, `fprintf`, `printf`) plus `main` and `exit` onto bounded in-memory buffers without modifying upstream `3rdparty/abcmidi` sources.
- **Process isolation:** Each conversion runs a short-lived subprocess over anonymous binary pipes with framed request (`SMFS`) and response (`SMFO`) envelopes, hard input/output/stderr byte caps, and wall-clock timeouts.
- **Strict host-file isolation:** `abc_to_midi(text)` with `base_dir=None` performs zero host filesystem access and denies all `%%abc-include` / `%%MIDI ptstress` file opens. Passing `base_dir` packs only direct canonical relative regular files strictly inside `base_dir`, rejecting traversal (`..`), absolute paths, Windows drive/UNC paths, non-regular files, and symlink escapes.
- **Strict `exit(1)` completeness gate:** Converter diagnostics (`printf` / `fprintf(stdout, ...)`) route strictly to `stderr`. An `abc2midi` exit status of `1` is accepted only when the virtual output handle was cleanly closed (`output_closed == 1`) and the SMF envelope check verifies `MThd`, every declared `MTrk`, `EndOfTrack` (`FF 2F 00`), and zero trailing bytes.

## Python Bridge API

```python
from pathlib import Path
from symusic_abc import abc_to_midi, midi_to_abc

midi_bytes, warnings = abc_to_midi("X:1\nM:4/4\nL:1/4\nK:C\nC D E F|\n")
abc_text, warnings = midi_to_abc(midi_bytes)
```

- `abc_to_midi(abc_text: str, *, tune: int | None = None, base_dir: os.PathLike[str] | str | None = None, timeout: float | None = 30.0) -> tuple[bytes, list[str]]`
- `midi_to_abc(midi_bytes: bytes, *, title: str | None = None, timeout: float | None = 30.0) -> tuple[str, list[str]]`

## License

This package is distributed under the **GNU General Public License v2.0 or later (`GPL-2.0-or-later`)** because it bundles `abcmidi`. See [LICENSE](LICENSE). Core `symusic` remains pure MIT and imports `symusic_abc` lazily only when ABC methods are invoked.
