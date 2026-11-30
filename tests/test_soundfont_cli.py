"""Standalone tests for assets/soundfonts.json, _soundfont.py, skill.py, and _cli.py."""

from __future__ import annotations

import io
import json
import os
import ssl
import threading
import urllib.request
from hashlib import sha384
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
from typing import Any
from urllib.error import URLError

import pytest
from click.testing import CliRunner
from symusic import _cli, _soundfont, skill

PAYLOAD = b"synthetic soundfont bytes for sha384 verification"
PAYLOAD_SHA384 = sha384(PAYLOAD).hexdigest()


def _write_test_manifest(
    tmp_path: Path, url: str = "https://example.com/test.sf3"
) -> Path:
    manifest = tmp_path / "soundfonts.json"
    manifest.write_text(
        json.dumps(
            {
                "schemaVersion": 1,
                "default": "test_sf3",
                "presets": {
                    "test_sf3": {
                        "filename": "test.sf3",
                        "url": url,
                        "sha384": PAYLOAD_SHA384,
                        "license": "MIT",
                        "description": "Test SF3",
                    }
                },
            }
        ),
        encoding="utf-8",
    )
    return manifest


# ---------------------------------------------------------------------------
# assets/soundfonts.json & _soundfont.py
# ---------------------------------------------------------------------------


def test_repo_soundfonts_manifest_schema() -> None:
    presets = _soundfont.load_manifest()
    assert "musescore_general_sf3" in presets
    assert "musescore_general_sf2" in presets
    sf3 = presets["musescore_general_sf3"]
    sf2 = presets["musescore_general_sf2"]
    assert sf3.filename == "MuseScore_General.sf3"
    assert sf2.filename == "MuseScore_General.sf2"
    assert len(sf3.sha384) == 96
    assert len(sf2.sha384) == 96
    assert sf3.license == "MIT"
    assert "musescore_general_sf3" in _soundfont.list_soundfonts()


def test_soundfont_path_has_no_side_effect(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    manifest = _write_test_manifest(tmp_path)

    def unexpected_download(*args: Any, **kwargs: Any) -> Any:
        pytest.fail("soundfont_path must not open the network")

    monkeypatch.setattr(urllib.request, "urlopen", unexpected_download)
    dest = _soundfont.soundfont_path(
        "test_sf3", cache_dir=tmp_path / "cache", manifest_path=manifest
    )
    assert dest == tmp_path / "cache" / "test.sf3"
    assert not dest.exists()
    assert not dest.parent.exists()
    assert not _soundfont.verify_soundfont(dest, PAYLOAD_SHA384)

    with pytest.raises(ValueError, match="Unknown SoundFont preset"):
        _soundfont.get_soundfont_preset("missing_preset", manifest_path=manifest)


def test_verify_cache_reused_and_invalidated(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    target = tmp_path / "cached.sf3"
    target.write_bytes(PAYLOAD)
    original_sha384 = sha384
    calls: list[None] = []

    def counting_sha384() -> Any:
        calls.append(None)
        return original_sha384()

    monkeypatch.setattr(_soundfont, "sha384", counting_sha384)
    assert _soundfont.verify_soundfont(target, PAYLOAD_SHA384)
    assert _soundfont.verify_soundfont(target, PAYLOAD_SHA384)
    assert len(calls) == 1

    # Replacing the file invalidates the open-file fstat identity cache.
    replacement = tmp_path / "replacement.part"
    replacement.write_bytes(b"!" * len(PAYLOAD))
    replacement.replace(target)
    assert not _soundfont.verify_soundfont(target, PAYLOAD_SHA384)
    assert len(calls) == 2


def test_download_soundfont_atomic_local_http_and_force(tmp_path: Path) -> None:
    requests_seen: list[str] = []

    class Handler(BaseHTTPRequestHandler):
        def do_GET(self) -> None:
            requests_seen.append(self.path)
            self.send_response(200)
            self.send_header("Content-Length", str(len(PAYLOAD)))
            self.end_headers()
            self.wfile.write(PAYLOAD)

        def log_message(self, format: str, *args: Any) -> None:  # noqa: A002
            return

    server = HTTPServer(("127.0.0.1", 0), Handler)
    port = server.server_address[1]
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        manifest = _write_test_manifest(
            tmp_path, url=f"http://127.0.0.1:{port}/test.sf3"
        )
        cache_dir = tmp_path / "cache"
        cache_dir.mkdir()
        dest = cache_dir / "test.sf3"
        dest.write_bytes(b"corrupt previous copy")

        result = _soundfont.download_soundfont(
            "test_sf3", cache_dir=cache_dir, manifest_path=manifest
        )
        assert result == dest
        assert dest.read_bytes() == PAYLOAD
        assert list(cache_dir.iterdir()) == [dest]
        assert len(requests_seen) == 1

        # Second call hits verified cache without network.
        assert (
            _soundfont.download_soundfont(
                "test_sf3", cache_dir=cache_dir, manifest_path=manifest
            )
            == dest
        )
        assert len(requests_seen) == 1

        # force=True re-downloads and verifies before atomic replace.
        assert (
            _soundfont.download_soundfont(
                "test_sf3", cache_dir=cache_dir, force=True, manifest_path=manifest
            )
            == dest
        )
        assert len(requests_seen) == 2
    finally:
        server.shutdown()
        server.server_close()
        thread.join(timeout=2)


@pytest.mark.parametrize("failure", ["url", "ssl", "digest"])
def test_failed_download_preserves_destination_and_formats_path(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch, failure: str
) -> None:
    manifest = _write_test_manifest(tmp_path)
    cache_dir = tmp_path / "cache"
    cache_dir.mkdir()
    dest = cache_dir / "test.sf3"
    dest.write_bytes(b"previous copy")

    class FailingStream:
        def __enter__(self) -> FailingStream:
            return self

        def __exit__(self, *args: Any) -> None:
            return None

        def read(self, size: int) -> bytes:
            msg = "connection reset"
            raise ssl.SSLError(msg)

    def fake_urlopen(url: str, *, timeout: float) -> Any:
        assert timeout > 0
        if failure == "url":
            reason = "offline"
            raise URLError(reason)
        if failure == "ssl":
            return FailingStream()
        return io.BytesIO(b"wrong bytes")

    monkeypatch.setattr(urllib.request, "urlopen", fake_urlopen)
    with pytest.raises(ConnectionError) as exc_info:
        _soundfont.download_soundfont(
            "test_sf3", cache_dir=cache_dir, manifest_path=manifest
        )
    # Error message must include the concrete filesystem path (not a bound-method repr).
    assert str(dest) in str(exc_info.value)
    assert "bound method" not in str(exc_info.value)
    assert dest.read_bytes() == b"previous copy"
    assert list(cache_dir.iterdir()) == [dest]


def test_download_soundfont_validates_timeout(tmp_path: Path) -> None:
    manifest = _write_test_manifest(tmp_path)
    with pytest.raises(TypeError):
        _soundfont.download_soundfont("test_sf3", timeout=True, manifest_path=manifest)
    with pytest.raises(ValueError, match="positive and finite"):
        _soundfont.download_soundfont("test_sf3", timeout=0.0, manifest_path=manifest)
    with pytest.raises(ValueError, match="positive and finite"):
        _soundfont.download_soundfont(
            "test_sf3", timeout=float("nan"), manifest_path=manifest
        )


# ---------------------------------------------------------------------------
# skill.py
# ---------------------------------------------------------------------------


def test_skill_locate_read_and_install(tmp_path: Path) -> None:
    skill_dir = skill.path()
    assert (skill_dir / "SKILL.md").is_file()
    content = skill.read_skill()
    assert "symusic" in content

    dest = skill.install(tmp_path / "agent_skills")
    assert dest == tmp_path / "agent_skills" / "symusic"
    assert (dest / "SKILL.md").is_file()

    # Refuses overwrite without force=True.
    with pytest.raises(FileExistsError):
        skill.install(tmp_path / "agent_skills")

    # Replaces existing directory with force=True.
    marker = dest / "stale.txt"
    marker.write_text("old", encoding="utf-8")
    skill.install(tmp_path / "agent_skills", force=True)
    assert not marker.exists()
    assert (dest / "SKILL.md").is_file()

    # Replaces existing file or broken symlink with force=True.
    file_target = tmp_path / "file_parent" / "symusic"
    file_target.parent.mkdir()
    file_target.write_text("not a dir", encoding="utf-8")
    with pytest.raises(FileExistsError):
        skill.install(file_target.parent)
    skill.install(file_target.parent, force=True)
    assert (file_target / "SKILL.md").is_file()

    if hasattr(os, "symlink"):
        link_parent = tmp_path / "link_parent"
        link_parent.mkdir()
        broken = link_parent / "symusic"
        broken.symlink_to(tmp_path / "does_not_exist")
        with pytest.raises(FileExistsError):
            skill.install(link_parent)
        skill.install(link_parent, force=True)
        assert not broken.is_symlink()
        assert (broken / "SKILL.md").is_file()


@pytest.mark.parametrize(
    ("target", "expected_rel"),
    [
        ("agents", Path(".agents/skills/symusic")),
        ("claude", Path(".claude/skills/symusic")),
        ("codex", Path(".codex/skills/symusic")),
        ("cursor", Path(".cursor/skills/symusic")),
        ("project", Path("skills/symusic")),
    ],
)
def test_skill_resolve_targets_and_global(
    tmp_path: Path, target: str, expected_rel: Path
) -> None:
    local_dest = skill.resolve_install_destination(
        target, global_install=False, cwd=tmp_path
    )
    assert local_dest == tmp_path / expected_rel

    if target == "project":
        with pytest.raises(ValueError, match="project"):
            skill.resolve_install_destination(target, global_install=True, cwd=tmp_path)
    else:
        global_dest = skill.resolve_install_destination(
            target, global_install=True, cwd=tmp_path
        )
        assert global_dest == Path.home() / expected_rel


# ---------------------------------------------------------------------------
# _cli.py (click CLI: version, skill show/path/install, exit codes 0/1/2/4)
# ---------------------------------------------------------------------------


def test_cli_version_plain_and_json() -> None:
    runner = CliRunner()
    plain = runner.invoke(_cli.cli, ["version"])
    assert plain.exit_code == _cli.EXIT_OK
    assert "symusic " in plain.output
    assert "c_abi: v1" in plain.output

    as_json = runner.invoke(_cli.cli, ["version", "--json"])
    assert as_json.exit_code == _cli.EXIT_OK
    data = json.loads(as_json.output)
    assert data["schemaVersion"] == 1
    assert isinstance(data["version"], str)
    assert data["version"]
    assert isinstance(data["python"], str)
    assert "." in data["python"]
    assert data["cAbiVersion"] == 1
    assert isinstance(data["backends"]["fluidsynth"], bool)
    assert isinstance(data["backends"]["abc"], bool)
    assert Path(data["includeDir"]).is_absolute()


def test_cli_skill_show_path_and_install(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    runner = CliRunner()

    show_res = runner.invoke(_cli.cli, ["skill", "show"])
    assert show_res.exit_code == _cli.EXIT_OK
    assert show_res.output == skill.read_skill()

    path_res = runner.invoke(_cli.cli, ["skill", "path"])
    assert path_res.exit_code == _cli.EXIT_OK
    assert Path(path_res.output.strip()) == skill.path()

    # Project root is always cwd (never walking up for .git/pyproject.toml).
    nested = tmp_path / "repo" / "subdir"
    nested.mkdir(parents=True)
    (tmp_path / "repo" / "pyproject.toml").write_text("", encoding="utf-8")
    monkeypatch.chdir(nested)

    install_default = runner.invoke(_cli.cli, ["skill", "install"])
    assert install_default.exit_code == _cli.EXIT_OK
    expected = nested / ".agents" / "skills" / "symusic"
    assert Path(install_default.output.strip()) == expected
    assert (expected / "SKILL.md").is_file()

    # Existing destination without --force exits 2.
    conflict = runner.invoke(_cli.cli, ["skill", "install"])
    assert conflict.exit_code == _cli.EXIT_USAGE

    # With --force succeeds with exit 0.
    forced = runner.invoke(_cli.cli, ["skill", "install", "--force"])
    assert forced.exit_code == _cli.EXIT_OK

    # --target project --global exits 2.
    bad_combo = runner.invoke(
        _cli.cli, ["skill", "install", "--target", "project", "--global"]
    )
    assert bad_combo.exit_code == _cli.EXIT_USAGE

    # --global installs under home (monkeypatched to tmp_path).
    fake_home = tmp_path / "home"
    fake_home.mkdir()
    monkeypatch.setattr(Path, "home", staticmethod(lambda: fake_home))
    global_res = runner.invoke(
        _cli.cli, ["skill", "install", "--target", "claude", "--global"]
    )
    assert global_res.exit_code == _cli.EXIT_OK
    assert (fake_home / ".claude" / "skills" / "symusic" / "SKILL.md").is_file()


def test_cli_exit_codes_4_2_and_1_and_json_errors(
    monkeypatch: pytest.MonkeyPatch, capsys: pytest.CaptureFixture[str]
) -> None:
    # Missing bundled skill -> exit code 4 (IO_ERROR).
    def missing_skill() -> Path:
        msg = "skill missing"
        raise FileNotFoundError(msg)

    monkeypatch.setattr(skill, "path", missing_skill)
    assert _cli.main(["skill", "path"]) == _cli.EXIT_IO
    assert _cli.main(["skill", "show"]) == _cli.EXIT_IO
    capsys.readouterr()

    # Unknown option with --json -> exit code 2 and structured JSON error on stderr.
    rc = _cli.main(["version", "--unknown-flag", "--json"])
    assert rc == _cli.EXIT_USAGE
    captured = capsys.readouterr()
    assert captured.out == ""
    err_obj = json.loads(captured.err)
    assert err_obj["schemaVersion"] == 1
    assert err_obj["code"] == "USAGE"
    assert "unknown-flag" in err_obj["message"]

    # Unclassified internal failure -> exit code 1 and JSON INTERNAL error on stderr.
    def boom() -> dict[str, Any]:
        msg = "unexpected failure"
        raise RuntimeError(msg)

    monkeypatch.setattr(_cli, "_version_payload", boom)
    rc_internal = _cli.main(["version", "--json"])
    assert rc_internal == _cli.EXIT_INTERNAL
    captured_internal = capsys.readouterr()
    err_internal = json.loads(captured_internal.err)
    assert err_internal == {
        "schemaVersion": 1,
        "code": "INTERNAL",
        "message": "unexpected failure",
    }
