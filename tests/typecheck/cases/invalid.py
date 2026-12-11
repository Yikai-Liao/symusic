# pyright: strict
from symusic import (
    ControlChange,
    EventList,
    Note,
    Score,
    Second,
    TextEvent,
    Tick,
    Track,
    download_soundfont,
)

score = Score()
seconds = Score(ttype=Second)
second_note = Note(0.0, 0.5, 60, ttype=Second)

score.tracks[0].notes.append(second_note)  # rejected
score.tracks[0].notes = [second_note]  # rejected
score.shift_time(0.5)  # rejected
score.to("second")  # rejected
Score(ttype="tick")  # rejected
score.resample(480, min_duration=0.5)  # rejected
seconds.resample(480, min_duration=0.5)  # rejected
seconds.pianoroll()  # rejected
score.clip(0, 960, head="unknown")  # rejected
score.clip(0.5, 1.5)  # rejected
score.beats(0.5)  # rejected
Score.from_midi(b"", overflow="bad")  # rejected
download_soundfont("custom")  # rejected
download_soundfont(timeout=60)  # rejected

notes = score.tracks[0].notes
notes += [second_note]  # rejected
wrong_unit: Score[Tick] = seconds  # rejected
note_tick = Note(0, 480, 60)
note_tick.end = 960  # rejected
controls = EventList(ControlChange)
controls.shift_pitch(2)  # rejected
texts = EventList(TextEvent)
texts.to_numpy()  # rejected

Track(channel="3")  # rejected
