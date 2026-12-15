import shutil
import subprocess
import textwrap
from pathlib import Path

import pytest

import melody_source as ms

HAS_CPP = shutil.which("cpp") is not None or shutil.which("gcc") is not None
HAS_GXX = shutil.which("g++") is not None
PROJECT_ROOT = Path(__file__).resolve().parent.parent

pytestmark = pytest.mark.skipif(not HAS_CPP, reason="C preprocessor not available")

HEADER = textwrap.dedent("""\
    #ifndef LIB_MELODY_H
    #define LIB_MELODY_H

    #include <stdint.h>

    enum MelodyType
    {
        beep,
        tune,
        melody_count,
    };

    enum OtherSound
    {
        started,
        sound_count,
    };

    enum Tone
    {
        NotePause = 0,
        NoteC4 = 262,
        NoteD4 = 294,
        NoteE4 = 330,
        NoteC8 = 4186,
    };

    struct Note
    {
        enum Tone pitch;
        uint8_t beats;
    };

    constexpr struct Note end_of_melody = {NotePause, 0};

    #endif // LIB_MELODY_H
""")

SOURCE = textwrap.dedent("""\
    #include "melody.h"

    #define PROGMEM

    PROGMEM const Note beep_melody[] = {
        {NoteC8, 8},
        {NotePause, 8},
        end_of_melody,
    };

    #define STACCATO(N, D) {N, D/2}, {NotePause, D/2}

    PROGMEM const Note tune_melody[] = {
        // A comment that should survive
        STACCATO(NoteC4, 4),
        {NoteD4, 2}, {NoteE4, 2},
        end_of_melody,
    };

    PROGMEM const Note started_cue[] = {
        {NoteC4, 1},
        end_of_melody,
    };

    // Must match the order of the MelodyType enum
    const Note *melodies[] = {
        // Melodies first
        beep_melody,
        tune_melody,
    };

    // Must match the order of OtherSound enum
    const Note *sounds[] = {
        started_cue,
    };
""")


@pytest.fixture
def root(tmp_path):
    folder = tmp_path / ms.MELODY_DIR
    folder.mkdir(parents=True)
    (folder / "melody.h").write_text(HEADER)
    (folder / "melody.cpp").write_text(SOURCE)
    (folder / "buzzer.h").write_text("static constexpr uint16_t beat_ms = 75;\n")
    return tmp_path


def model_of(source):
    """The model the editor would send back without any edits."""
    return {
        group["key"]: [dict(m, source=m["array"]) for m in group["melodies"]]
        for group in ms.to_json(source)["groups"]
    }


def melody(model, enum_name):
    return next(m for group in model.values() for m in group if m["enum"] == enum_name)


class TestLoad:
    def test_reads_melodies_with_macros_expanded(self, root):
        source = ms.load(root)
        assert [("NoteC4", 2), (ms.PAUSE, 2), ("NoteD4", 2), ("NoteE4", 2)] == source.notes["tune_melody"]

    def test_pairs_enum_names_with_arrays(self, root):
        groups = ms.to_json(ms.load(root))["groups"]
        assert [("beep", "beep_melody"), ("tune", "tune_melody")] == [
            (m["enum"], m["array"]) for m in groups[0]["melodies"]
        ]
        assert [("started", "started_cue")] == [(m["enum"], m["array"]) for m in groups[1]["melodies"]]

    def test_reads_beat_length(self, root):
        assert 75 == ms.load(root).beat_ms

    def test_tones_are_sorted_without_pause(self, root):
        tones = ms.to_json(ms.load(root))["tones"]
        assert ["NoteC4", "NoteD4", "NoteE4", "NoteC8"] == [t["name"] for t in tones]

    def test_table_and_enum_must_match(self, root):
        h = root / ms.H_PATH
        h.write_text(h.read_text().replace("    tune,\n", "    tune,\n    extra,\n"))
        with pytest.raises(ms.MelodySourceError, match="has 2 entries"):
            ms.load(root)

    def test_finds_references_outside_the_melody_files(self, root):
        app = root / "lib" / "app.cpp"
        app.write_text("void f() { play(tune); /* beep */ }\n")
        assert {"tune": ["lib/app.cpp"]} == ms.find_references(ms.load(root))


class TestApply:
    def test_unchanged_model_gives_identical_files(self, root):
        source = ms.load(root)
        assert (source.cpp_text, source.h_text) == ms.apply(source, model_of(source))

    def test_merged_pauses_do_not_count_as_a_change(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["notes"] = [["NoteC8", 8], [ms.PAUSE, 3], [ms.PAUSE, 5]]
        assert source.cpp_text == ms.apply(source, model)[0]

    def test_touching_notes_of_the_same_tone_are_merged(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "tune")["notes"] = [["NoteC4", 2], ["NoteC4", 3], ["NoteD4", 1], [ms.PAUSE, 1]]
        cpp, _ = ms.apply(source, model)
        assert "    {NoteC4, 5},\n    {NoteD4, 1},\n    {NotePause, 1},\n    end_of_melody," in cpp

    def test_merged_notes_do_not_count_as_a_change(self, root):
        """An array written with touching notes of the same tone is kept as written."""
        path = root / ms.CPP_PATH
        path.write_text(path.read_text().replace("{NoteC8, 8},", "{NoteC8, 5}, {NoteC8, 3},"))
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["notes"] = [["NoteC8", 8], [ms.PAUSE, 8]]
        assert source.cpp_text == ms.apply(source, model)[0]

    def test_changed_melody_is_regenerated_and_others_kept(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["notes"] = [["NoteC4", 4], [ms.PAUSE, 4]]
        cpp, h = ms.apply(source, model)
        assert h == source.h_text
        expected = textwrap.dedent("""\
            PROGMEM const Note beep_melody[] = {
                {NoteC4, 4},
                {NotePause, 4},
                end_of_melody,
            };
        """)
        assert expected in cpp
        assert "// A comment that should survive" in cpp
        assert "STACCATO(NoteC4, 4)," in cpp
        assert cpp == source.cpp_text.replace("{NoteC8, 8},\n    {NotePause, 8}", "{NoteC4, 4},\n    {NotePause, 4}")

    def test_rename(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "tune").update(enum="song", array="song_melody")
        cpp, h = ms.apply(source, model)
        assert "    song,\n" in h and "tune" not in h
        assert "PROGMEM const Note song_melody[]" in cpp
        assert "    song_melody,\n" in cpp and "tune_melody" not in cpp

    def test_new_melody_goes_after_its_group(self, root):
        source = ms.load(root)
        model = model_of(source)
        model["melodies"].append({"enum": "alarm", "array": "alarm_melody", "source": None, "notes": [["NoteE4", 3]]})
        cpp, h = ms.apply(source, model)
        assert "    tune,\n    alarm,\n    melody_count," in h
        assert cpp.index("tune_melody[]") < cpp.index("alarm_melody[]") < cpp.index("started_cue[]")
        assert "    // Melodies first\n    beep_melody,\n    tune_melody,\n    alarm_melody,\n};" in cpp

    def test_delete(self, root):
        source = ms.load(root)
        model = model_of(source)
        model["melodies"] = [m for m in model["melodies"] if m["enum"] != "beep"]
        cpp, h = ms.apply(source, model)
        assert "beep" not in h
        assert "beep_melody" not in cpp
        assert "\n\n\n" not in cpp

    def test_delete_all_of_a_group_and_add_new(self, root):
        source = ms.load(root)
        model = model_of(source)
        model["sounds"] = [{"enum": "done", "array": "done_cue", "source": None, "notes": [["NoteC8", 2]]}]
        cpp, h = ms.apply(source, model)
        assert "started" not in h and "    done,\n    sound_count," in h
        assert "started_cue" not in cpp
        new_array = "done_cue[] = {\n    {NoteC8, 2},\n    end_of_melody,\n};\n"
        assert new_array + "\n// Must match the order of the MelodyType" in cpp

    def test_reorder(self, root):
        source = ms.load(root)
        model = model_of(source)
        model["melodies"].reverse()
        cpp, h = ms.apply(source, model)
        assert "    tune,\n    beep,\n    melody_count," in h
        assert "    tune_melody,\n    beep_melody,\n};" in cpp

    def test_long_notes_are_split(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["notes"] = [["NoteC8", 300], [ms.PAUSE, 1]]
        cpp, _ = ms.apply(source, model)
        assert "{NoteC8, 255},\n    {NoteC8, 45},\n    {NotePause, 1}," in cpp

    def test_keeps_crlf_line_endings(self, root):
        path = root / ms.CPP_PATH
        path.write_bytes(path.read_bytes().replace(b"\n", b"\r\n"))
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["notes"] = [["NoteC4", 1]]
        ms.write(source, *ms.apply(source, model))
        data = path.read_bytes()
        assert b"{NoteC4, 1},\r\n" in data and b"\n" not in data.replace(b"\r\n", b"")


class TestValidation:
    @pytest.mark.parametrize(
        "change, message",
        [
            (dict(enum="2fast"), "not a valid C++ identifier"),
            (dict(array="beep"), "used more than once"),
            (dict(enum="melody_count"), "already used for something else"),
            (dict(enum="NoteC4"), "already used for something else"),
            (dict(enum="delete"), "already used for something else"),
            (dict(enum="started"), "used more than once"),
            (dict(notes=[]), "needs a length"),
            (dict(notes=[["NoteX", 1]]), "invalid note"),
            (dict(notes=[["NoteC4", -1]]), "invalid note"),
            (dict(notes=[["NoteC4", 1], ["NoteD4", 1]] * 128), "more than the buzzer can index"),
            (dict(source="nope"), "unknown source"),
            (dict(source="tune_melody"), "More than one melody claims"),
        ],
    )
    def test_rejects(self, root, change, message):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep").update(change)
        with pytest.raises(ms.ValidationError) as error:
            ms.apply(source, model)
        assert any(message in e for e in error.value.errors), error.value.errors

    def test_group_cannot_be_empty(self, root):
        source = ms.load(root)
        model = model_of(source)
        model["sounds"] = []
        with pytest.raises(ms.ValidationError, match="at least one"):
            ms.apply(source, model)


class TestProject:
    """Against the real melody.cpp and melody.h of this repository."""

    def test_round_trip_is_identical(self):
        source = ms.load(PROJECT_ROOT)
        assert (source.cpp_text, source.h_text) == ms.apply(source, model_of(source))

    @pytest.mark.skipif(not HAS_GXX, reason="g++ not available")
    def test_regenerated_code_compiles_and_plays_the_same(self, tmp_path):
        source = ms.load(PROJECT_ROOT)
        model = model_of(source)
        before = {m["array"]: m["notes"] for group in model.values() for m in group}
        for group in model.values():
            for m in group:
                m["array"] += "_new"  # forces every array to be regenerated
        cpp, h = ms.apply(source, model)
        folder = tmp_path / ms.MELODY_DIR
        folder.mkdir(parents=True)
        (folder / "melody.cpp").write_text(cpp)
        (folder / "melody.h").write_text(h)
        subprocess.run(["g++", "-std=c++17", "-fsyntax-only", str(folder / "melody.cpp")], check=True)
        after = ms.load(tmp_path)
        for array, notes in before.items():
            assert ms.normalize(map(tuple, notes)) == after.notes[array + "_new"]
