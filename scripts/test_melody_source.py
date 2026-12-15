import re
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

    #include "melodies/__enums__.h"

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

    #define BPM(bpm) ((60000U / 4 + (bpm) / 2) / (bpm))

    struct Melody
    {
        const Note *notes;
        uint16_t beat_ms;
    };

    #endif // LIB_MELODY_H
""")

SOURCE = textwrap.dedent("""\
    #include "melody.h"

    #define PROGMEM

    #include "melodies/__all__.h"
""")

INIT = textwrap.dedent("""\
    #pragma once
    #include "../melody.h"

    #ifndef PROGMEM
    #define PROGMEM
    #endif

    #define STACCATO(N, D) {N, D/2}, {NotePause, D/2}
""")

NAMES = {"melodies": ["beep", "tune"], "sounds": ["started"]}

FILES = {
    "beep.h": textwrap.dedent("""\
        #pragma once
        #include "__init__.h"

        constexpr uint16_t beep_beat_ms = BPM(100);

        PROGMEM const Note beep_notes[] = {
            {NoteC8, 8},
            {NotePause, 8},
            end_of_melody,
        };
    """),
    "tune.h": textwrap.dedent("""\
        // A tune
        #pragma once
        #include "__init__.h"

        constexpr uint16_t tune_beat_ms = BPM(140);

        PROGMEM const Note tune_notes[] = {
            // A comment that should survive
            STACCATO(NoteC4, 4),
            {NoteD4, 2}, {NoteE4, 2},
            end_of_melody,
        };
    """),
    "started.h": textwrap.dedent("""\
        #pragma once
        #include "__init__.h"

        constexpr uint16_t started_beat_ms = BPM(120);

        PROGMEM const Note started_notes[] = {
            {NoteC4, 1},
            end_of_melody,
        };
    """),
}


def path(file_name):
    return ms.FOLDER / file_name


@pytest.fixture
def root(tmp_path):
    folder = tmp_path / ms.FOLDER
    folder.mkdir(parents=True)
    (tmp_path / ms.H_PATH).write_text(HEADER)
    (tmp_path / ms.CPP_PATH).write_text(SOURCE)
    (folder / "__init__.h").write_text(INIT)
    (tmp_path / ms.ENUMS_PATH).write_text(ms.generate_enums(NAMES))
    (tmp_path / ms.ALL_PATH).write_text(ms.generate_all(NAMES))
    for name, text in FILES.items():
        (folder / name).write_text(text)
    return tmp_path


def model_of(source):
    """The model the editor would send back without any edits."""
    return {
        group["key"]: [dict(m, source=m["enum"]) for m in group["melodies"]]
        for group in ms.to_json(source)["groups"]
    }


def melody(model, name):
    return next(m for group in model.values() for m in group if m["enum"] == name)


def names_of(source):
    return {key: [m.name for m in melodies] for key, melodies in source.melodies.items()}


class TestLoad:
    def test_reads_melodies_with_macros_expanded(self, root):
        source = ms.load(root)
        assert [("NoteC4", 2), (ms.PAUSE, 2), ("NoteD4", 2), ("NoteE4", 2)] == source.by_name["tune"].notes

    def test_lists_the_melodies_in_the_order_of_the_enums(self, root):
        groups = ms.to_json(ms.load(root))["groups"]
        assert [("beep", path("beep.h").as_posix()), ("tune", path("tune.h").as_posix())] == [
            (m["enum"], m["file"]) for m in groups[0]["melodies"]
        ]
        assert ["started"] == [m["enum"] for m in groups[1]["melodies"]]

    def test_keeps_the_order_in_the_enums(self, root):
        (root / ms.ENUMS_PATH).write_text(ms.generate_enums({"melodies": ["tune", "beep"], "sounds": ["started"]}))
        assert {"melodies": ["tune", "beep"], "sounds": ["started"]} == names_of(ms.load(root))

    def test_reads_tempos(self, root):
        groups = ms.to_json(ms.load(root))["groups"]
        assert [100, 140] == [m["bpm"] for m in groups[0]["melodies"]]
        assert [120] == [m["bpm"] for m in groups[1]["melodies"]]

    def test_tones_are_sorted_without_pause(self, root):
        tones = ms.to_json(ms.load(root))["tones"]
        assert ["NoteC4", "NoteD4", "NoteE4", "NoteC8"] == [t["name"] for t in tones]

    def test_a_new_file_is_added_at_the_end_of_the_melodies(self, root):
        (root / path("alarm.h")).write_text(ms.generate_file("alarm", 90, [("NoteE4", 3)]))
        assert {"melodies": ["beep", "tune", "alarm"], "sounds": ["started"]} == names_of(ms.load(root))

    def test_a_name_whose_file_is_gone_is_dropped(self, root):
        (root / path("tune.h")).unlink()
        source = ms.load(root)
        assert {"melodies": ["beep"], "sounds": ["started"]} == names_of(source)
        changes = ms.apply(source, model_of(source))
        assert {ms.ENUMS_PATH, ms.ALL_PATH} == set(changes)
        assert "tune" not in changes[ms.ENUMS_PATH]

    def test_works_without_the_generated_files(self, root):
        (root / ms.ENUMS_PATH).unlink()
        (root / ms.ALL_PATH).unlink()
        source = ms.load(root)
        assert {"melodies": ["beep", "started", "tune"], "sounds": []} == names_of(source)

    @pytest.mark.parametrize(
        "file_name, text, message",
        [
            ("beep.h", FILES["beep.h"].replace("BPM(100)", "100"), "expected `constexpr uint16_t beep_beat_ms"),
            ("beep.h", FILES["beep.h"].replace("const Note", "const int"), "expected `PROGMEM const Note beep_notes"),
            ("beep.h", FILES["beep.h"].replace("beep_beat_ms", "boop_beat_ms"), "expected names starting with beep_"),
            ("beep.h", FILES["beep.h"].replace("    end_of_melody,\n", ""), "must end with end_of_melody"),
            ("my-song.h", FILES["beep.h"], "must be named <C++ identifier>.h"),
        ],
    )
    def test_rejects_files_it_cannot_handle(self, root, file_name, text, message):
        (root / path(file_name)).write_text(text)
        with pytest.raises(ms.MelodySourceError, match=re.escape(message)):
            ms.load(root)

    def test_finds_references_outside_the_melody_files(self, root):
        app = root / "lib" / "app.cpp"
        app.write_text("void f() { play(tune); /* beep */ }\n")
        assert {"tune": ["lib/app.cpp"]} == ms.find_references(ms.load(root))


class TestGenerate:
    def test_enums(self):
        text = ms.generate_enums(NAMES)
        assert "enum MelodyType\n{\n    beep,\n    tune,\n    melody_count,\n};" in text
        assert "enum OtherSound\n{\n    started,\n    sound_count,\n};" in text

    def test_all(self):
        text = ms.generate_all(NAMES)
        assert '#include "beep.h"\n#include "tune.h"\n#include "started.h"\n' in text
        assert "PROGMEM const Melody melodies[] = {\n    {beep_notes, beep_beat_ms},\n    {tune_notes, tune_beat_ms},\n};" in text
        assert "PROGMEM const Melody sounds[] = {\n    {started_notes, started_beat_ms},\n};" in text


class TestApply:
    def test_unchanged_model_changes_nothing(self, root):
        source = ms.load(root)
        assert {} == ms.apply(source, model_of(source))

    def test_merged_pauses_do_not_count_as_a_change(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["notes"] = [["NoteC8", 8], [ms.PAUSE, 3], [ms.PAUSE, 5]]
        assert {} == ms.apply(source, model)

    def test_touching_notes_of_the_same_tone_are_merged(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "tune")["notes"] = [["NoteC4", 2], ["NoteC4", 3], ["NoteD4", 1], [ms.PAUSE, 1]]
        changes = ms.apply(source, model)
        assert "    {NoteC4, 5},\n    {NoteD4, 1},\n    {NotePause, 1},\n    end_of_melody,\n};\n" in changes[path("tune.h")]

    def test_merged_notes_do_not_count_as_a_change(self, root):
        """A file written with touching notes of the same tone is kept as written."""
        file = root / path("beep.h")
        file.write_text(file.read_text().replace("{NoteC8, 8},", "{NoteC8, 5}, {NoteC8, 3},"))
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["notes"] = [["NoteC8", 8], [ms.PAUSE, 8]]
        assert {} == ms.apply(source, model)

    def test_changed_notes_rewrite_only_that_file(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["notes"] = [["NoteC4", 4], [ms.PAUSE, 4]]
        expected = textwrap.dedent("""\
            #pragma once
            #include "__init__.h"

            constexpr uint16_t beep_beat_ms = BPM(100);

            PROGMEM const Note beep_notes[] = {
                {NoteC4, 4},
                {NotePause, 4},
                end_of_melody,
            };
        """)
        assert {path("beep.h"): expected} == ms.apply(source, model)

    def test_changed_tempo_keeps_the_file_as_written(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "tune")["bpm"] = 90
        assert {path("tune.h"): FILES["tune.h"].replace("BPM(140)", "BPM(90)")} == ms.apply(source, model)

    def test_rename_moves_the_file_and_keeps_it_as_written(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "tune")["enum"] = "song"
        changes = ms.apply(source, model)
        renamed = FILES["tune.h"].replace("tune_beat_ms", "song_beat_ms").replace("tune_notes", "song_notes")
        assert renamed == changes[path("song.h")]
        assert changes[path("tune.h")] is None
        assert "    beep,\n    song,\n    melody_count," in changes[ms.ENUMS_PATH]
        assert "{song_notes, song_beat_ms}" in changes[ms.ALL_PATH]
        assert 4 == len(changes)

    def test_new_melody_gets_a_file_and_is_listed(self, root):
        source = ms.load(root)
        model = model_of(source)
        model["melodies"].append({"enum": "alarm", "source": None, "bpm": 90, "notes": [["NoteE4", 3]]})
        changes = ms.apply(source, model)
        assert ms.generate_file("alarm", 90, [("NoteE4", 3)]) == changes[path("alarm.h")]
        assert ms.generate_enums({"melodies": ["beep", "tune", "alarm"], "sounds": ["started"]}) == changes[ms.ENUMS_PATH]
        assert '#include "alarm.h"' in changes[ms.ALL_PATH]
        assert 3 == len(changes)

    def test_delete_removes_the_file_and_its_name(self, root):
        source = ms.load(root)
        model = model_of(source)
        model["melodies"] = [m for m in model["melodies"] if m["enum"] != "beep"]
        changes = ms.apply(source, model)
        assert changes[path("beep.h")] is None
        assert "beep" not in changes[ms.ENUMS_PATH] and "beep" not in changes[ms.ALL_PATH]
        assert 3 == len(changes)

    def test_delete_all_of_a_group_and_add_new(self, root):
        source = ms.load(root)
        model = model_of(source)
        model["sounds"] = [{"enum": "done", "source": None, "bpm": 120, "notes": [["NoteC8", 2]]}]
        changes = ms.apply(source, model)
        assert changes[path("started.h")] is None
        assert ms.generate_file("done", 120, [("NoteC8", 2)]) == changes[path("done.h")]
        assert "enum OtherSound\n{\n    done,\n    sound_count," in changes[ms.ENUMS_PATH]

    def test_reorder_only_changes_the_generated_files(self, root):
        source = ms.load(root)
        model = model_of(source)
        model["melodies"].reverse()
        changes = ms.apply(source, model)
        assert {ms.ENUMS_PATH, ms.ALL_PATH} == set(changes)
        assert "    tune,\n    beep,\n    melody_count," in changes[ms.ENUMS_PATH]

    def test_swapping_two_names_deletes_nothing(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["enum"] = "tmp"
        melody(model, "tune")["enum"] = "beep"
        melody(model, "tmp")["enum"] = "tune"
        changes = ms.apply(source, model)
        assert None not in changes.values()
        assert "constexpr uint16_t tune_beat_ms = BPM(100);" in changes[path("tune.h")]
        assert changes[path("beep.h")] == FILES["tune.h"].replace("tune_", "beep_")

    def test_long_notes_are_split(self, root):
        source = ms.load(root)
        model = model_of(source)
        # Fast enough that 255 beats stay within what the buzzer can wait for
        melody(model, "beep").update(bpm=300, notes=[["NoteC8", 300], [ms.PAUSE, 1]])
        changes = ms.apply(source, model)
        assert "{NoteC8, 255},\n    {NoteC8, 45},\n    {NotePause, 1}," in changes[path("beep.h")]

    def test_diff_shows_new_and_deleted_files(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "tune")["enum"] = "song"
        diff = ms.diff(source, ms.apply(source, model))
        assert f"--- /dev/null\n+++ b/{path('song.h').as_posix()}\n" in diff
        assert f"--- a/{path('tune.h').as_posix()}\n+++ /dev/null\n" in diff


class TestWrite:
    def test_writes_and_deletes_files(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "tune")["enum"] = "song"
        model["melodies"].append({"enum": "alarm", "source": None, "bpm": 90, "notes": [["NoteE4", 3]]})
        written, deleted = ms.write(source, ms.apply(source, model))
        assert [path(n).as_posix() for n in ("__all__.h", "__enums__.h", "alarm.h", "song.h")] == written
        assert [path("tune.h").as_posix()] == deleted
        after = ms.load(root)
        assert {"melodies": ["beep", "song", "alarm"], "sounds": ["started"]} == names_of(after)
        assert source.by_name["tune"].notes == after.by_name["song"].notes
        assert {} == ms.apply(after, model_of(after))

    def test_keeps_crlf_line_endings(self, root):
        file = root / path("beep.h")
        file.write_bytes(file.read_bytes().replace(b"\n", b"\r\n"))
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["notes"] = [["NoteC4", 1]]
        ms.write(source, ms.apply(source, model))
        data = file.read_bytes()
        assert b"{NoteC4, 1},\r\n" in data and b"\n" not in data.replace(b"\r\n", b"")


class TestValidation:
    @pytest.mark.parametrize(
        "change, message",
        [
            (dict(enum="2fast"), "not a valid C++ identifier"),
            (dict(enum="tune"), "used more than once"),
            (dict(enum="started"), "used more than once"),
            (dict(enum="Tune"), "differ only in case"),
            (dict(enum="_secret"), "starts with _"),
            (dict(enum="__all__"), "starts with _"),
            (dict(enum="tune_notes"), "clashes with the array or tempo of tune"),
            (dict(enum="melody_count"), "already used for something else"),
            (dict(enum="MelodyType"), "already used for something else"),
            (dict(enum="melodies"), "already used for something else"),
            (dict(enum="NoteC4"), "already used for something else"),
            (dict(enum="delete"), "already used for something else"),
            (dict(notes=[]), "needs a length"),
            (dict(notes=[["NoteX", 1]]), "invalid note"),
            (dict(notes=[["NoteC4", -1]]), "invalid note"),
            (dict(notes=[["NoteC4", 1], ["NoteD4", 1]] * 128), "more than the buzzer can index"),
            (dict(source="nope"), "unknown source"),
            (dict(source="tune"), "More than one melody claims"),
            (dict(bpm=None), "tempo"),
            (dict(bpm="fast"), "tempo"),
            (dict(bpm=True), "tempo"),
            (dict(bpm=120.5), "tempo"),
            (dict(bpm=ms.MIN_BPM - 1), "tempo"),
            (dict(bpm=ms.MAX_BPM + 1), "tempo"),
            (dict(bpm=10, notes=[["NoteC4", 30]]), "longer than the buzzer can wait"),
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
    """Against the real melody files of this repository."""

    def test_generated_files_are_up_to_date(self):
        source = ms.load(PROJECT_ROOT)
        changes = ms.apply(source, model_of(source))
        assert {} == changes, "Run scripts/melody_source.py to update " + ", ".join(p.name for p in changes)

    @pytest.mark.skipif(not HAS_GXX, reason="g++ not available")
    def test_regenerated_files_compile_and_play_the_same(self, tmp_path):
        shutil.copytree(PROJECT_ROOT / ms.MELODY_DIR, tmp_path / ms.MELODY_DIR)
        source = ms.load(tmp_path)
        model = model_of(source)
        for group in model.values():
            for m in group:
                m["source"] = None  # written anew from the notes alone
        ms.write(source, ms.apply(source, model))
        subprocess.run(["g++", "-std=c++17", "-fsyntax-only", str(tmp_path / ms.CPP_PATH)], check=True)
        after = ms.load(tmp_path)
        assert names_of(source) == names_of(after)
        for name, before in source.by_name.items():
            assert ms.normalize(before.notes) == after.by_name[name].notes
            assert before.bpm == after.by_name[name].bpm

    @pytest.mark.skipif(not HAS_GXX, reason="g++ not available")
    def test_beat_ms_rounds_like_the_bpm_macro(self, tmp_path):
        program = tmp_path / "bpm.cpp"
        program.write_text(
            '#include <cstdio>\n#include "melody.h"\n'
            f'int main() {{ for (unsigned b = {ms.MIN_BPM}; b <= {ms.MAX_BPM}; b++) printf("%u\\n", BPM(b)); }}\n'
        )
        binary = tmp_path / "bpm"
        include = PROJECT_ROOT / ms.MELODY_DIR
        subprocess.run(["g++", "-std=c++17", "-I", str(include), str(program), "-o", str(binary)], check=True)
        output = subprocess.run([str(binary)], check=True, capture_output=True, text=True).stdout
        assert [ms.beat_ms(b) for b in range(ms.MIN_BPM, ms.MAX_BPM + 1)] == [int(x) for x in output.split()]
