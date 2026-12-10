from __future__ import annotations

import ast
from pathlib import Path

import symusic
from symusic import _core

EXPECTED_CLASSES = {
    "Tick",
    "Quarter",
    "Second",
    "ParseError",
    "Note",
    "Pedal",
    "ControlChange",
    "PitchBend",
    "TimeSignature",
    "KeySignature",
    "Tempo",
    "TextEvent",
    "EventList",
    "TrackList",
    "Track",
    "Score",
}

EXPECTED_MEMBERS = {
    "Score": {
        "tpq",
        "tracks",
        "tempos",
        "time_signatures",
        "key_signatures",
        "markers",
        "copy",
        "clip",
        "from_midi",
        "read_midi",
        "to_midi",
        "write_midi",
        "notes_arrow",
        "__arrow_c_array__",
        "__arrow_c_stream__",
        "from_arrow",
        "to",
        "resample",
        "pianoroll",
        "beats",
        "downbeats",
    },
    "Track": {
        "name",
        "program",
        "is_drum",
        "notes",
        "controls",
        "pitch_bends",
        "lyrics",
        "pedals",
        "copy",
        "clip",
        "adjust_time",
        "pianoroll",
    },
    "Note": {
        "time",
        "duration",
        "end",
        "pitch",
        "velocity",
        "is_silent",
        "shift_time",
        "shift_pitch",
        "shift_velocity",
        "copy",
    },
    "Pedal": {"time", "duration", "end", "shift_time", "copy"},
    "ControlChange": {"time", "number", "value", "shift_time", "copy"},
    "PitchBend": {"time", "value", "shift_time", "copy"},
    "TimeSignature": {"time", "numerator", "denominator", "shift_time", "copy"},
    "KeySignature": {"time", "fifths", "minor", "tonic", "shift_time", "copy"},
    "Tempo": {"time", "qpm", "mspq", "shift_time", "copy"},
    "TextEvent": {"time", "text", "shift_time", "copy"},
    "EventList": {
        "append",
        "extend",
        "insert",
        "pop",
        "remove",
        "reverse",
        "sort",
        "is_sorted",
        "filtered",
        "to_numpy",
        "from_numpy",
        "__arrow_c_array__",
        "__arrow_c_stream__",
        "from_arrow",
        "shift_time",
        "adjust_time",
    },
    "TrackList": {
        "append",
        "extend",
        "insert",
        "pop",
        "remove",
        "reverse",
        "sort",
        "is_sorted",
        "filtered",
    },
}


def _member_names(class_node: ast.ClassDef) -> set[str]:
    methods = {
        node.name for node in class_node.body if isinstance(node, ast.FunctionDef)
    }
    attributes = {
        node.target.id
        for node in class_node.body
        if isinstance(node, ast.AnnAssign) and isinstance(node.target, ast.Name)
    }
    return methods | attributes


def test_stub_exposes_runtime_classes() -> None:
    stub = Path(_core.__file__).with_name("_core.pyi")
    assert stub.exists(), f"Missing generated stub at {stub}"
    text = stub.read_text(encoding="utf-8")
    assert "symusic::" not in text
    assert "pyvec::" not in text
    assert "std::" not in text

    module = ast.parse(text)
    classes = {
        node.name: node
        for node in module.body
        if isinstance(node, ast.ClassDef) and not node.name.startswith("_")
    }
    assert classes.keys() == EXPECTED_CLASSES
    assert set(symusic.__all__) >= EXPECTED_CLASSES

    assert [ast.unparse(base) for base in classes["EventList"].bases] == [
        "MutableSequence[_Event]"
    ]
    assert [ast.unparse(base) for base in classes["TrackList"].bases] == [
        "MutableSequence[Track[_Unit]]"
    ]
    for name in (
        "Score",
        "Track",
        "Note",
        "Pedal",
        "ControlChange",
        "PitchBend",
        "TimeSignature",
        "KeySignature",
        "Tempo",
        "TextEvent",
    ):
        assert [ast.unparse(base) for base in classes[name].bases] == ["Generic[_Unit]"]

    for name, members in EXPECTED_MEMBERS.items():
        assert members <= _member_names(classes[name]), name
