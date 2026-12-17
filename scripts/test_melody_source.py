import json
import re
import shutil
import subprocess
import textwrap
from pathlib import Path

import pytest

import melody_source as ms

HAS_GXX = shutil.which("g++") is not None
PROJECT_ROOT = Path(__file__).resolve().parent.parent

HEADER = textwrap.dedent("""\
    #ifndef LIB_MELODY_H
    #define LIB_MELODY_H

    #include <stdint.h>

    #include "melodies/__enums__.h"

    enum Tone
    {
        NotePause = 0,
        NoteC4 = 262, // = 1 in a comment is not a tone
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

NAMES = {"melodies": ["beep", "tune"], "sounds": ["started"]}

FILES = {
    "beep.json": textwrap.dedent("""\
        {
          "bpm": 100,
          "notes": [
            ["NoteC8", 8],
            ["NotePause", 8]
          ]
        }
    """),
    # Written by hand, on fewer lines
    "tune.json": '{"bpm": 140, "notes": [["NoteC4", 2], ["NotePause", 2], ["NoteD4", 2], ["NoteE4", 2]]}\n',
    "started.json": textwrap.dedent("""\
        {
          "bpm": 120,
          "notes": [
            ["NoteC4", 1]
          ]
        }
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
    for name, text in FILES.items():
        (folder / name).write_text(text)
    (tmp_path / ms.ORDER_PATH).write_text(ms.generate_order(NAMES))
    source = ms.load(tmp_path)
    ms.write(source, ms.apply(source, ms.unchanged_model(source)))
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
    def test_reads_melodies(self, root):
        source = ms.load(root)
        assert [("NoteC4", 2), (ms.PAUSE, 2), ("NoteD4", 2), ("NoteE4", 2)] == source.by_name["tune"].notes
        assert 140 == source.by_name["tune"].bpm

    def test_the_fixture_has_the_generated_files(self, root):
        assert (root / ms.ENUMS_PATH).is_file() and (root / ms.ALL_PATH).is_file()
        assert {} == ms.apply(ms.load(root), ms.unchanged_model(ms.load(root)))

    def test_lists_the_melodies_in_the_order_of_the_order_file(self, root):
        groups = ms.to_json(ms.load(root))["groups"]
        assert [("beep", path("beep.json").as_posix()), ("tune", path("tune.json").as_posix())] == [
            (m["enum"], m["file"]) for m in groups[0]["melodies"]
        ]
        assert ["started"] == [m["enum"] for m in groups[1]["melodies"]]

    def test_keeps_the_order_in_the_order_file(self, root):
        (root / ms.ORDER_PATH).write_text(ms.generate_order({"melodies": ["tune", "beep"], "sounds": ["started"]}))
        assert {"melodies": ["tune", "beep"], "sounds": ["started"]} == names_of(ms.load(root))

    def test_reads_tempos(self, root):
        groups = ms.to_json(ms.load(root))["groups"]
        assert [100, 140] == [m["bpm"] for m in groups[0]["melodies"]]
        assert [120] == [m["bpm"] for m in groups[1]["melodies"]]

    def test_tones_are_sorted_without_pause(self, root):
        tones = ms.to_json(ms.load(root))["tones"]
        assert ["NoteC4", "NoteD4", "NoteE4", "NoteC8"] == [t["name"] for t in tones]
        assert 262 == tones[0]["freq"]

    def test_a_new_file_is_added_at_the_end_of_the_melodies(self, root):
        (root / path("alarm.json")).write_text(ms.generate_file(90, [("NoteE4", 3)]))
        assert {"melodies": ["beep", "tune", "alarm"], "sounds": ["started"]} == names_of(ms.load(root))

    def test_a_name_whose_file_is_gone_is_dropped(self, root):
        (root / path("tune.json")).unlink()
        source = ms.load(root)
        assert {"melodies": ["beep"], "sounds": ["started"]} == names_of(source)
        changes = ms.apply(source, model_of(source))
        assert {ms.ORDER_PATH, ms.ENUMS_PATH, ms.ALL_PATH} == set(changes)
        assert "tune" not in changes[ms.ORDER_PATH] and "tune" not in changes[ms.ENUMS_PATH]

    def test_works_without_the_order_and_the_generated_files(self, root):
        for p in (ms.ORDER_PATH, ms.ENUMS_PATH, ms.ALL_PATH):
            (root / p).unlink()
        source = ms.load(root)
        assert {"melodies": ["beep", "started", "tune"], "sounds": []} == names_of(source)

    @pytest.mark.parametrize(
        "file_name, text, message",
        [
            ("beep.json", '{"bpm": 100, "notes": [["NoteC8", 8],]}', "not valid JSON"),
            ("beep.json", '{"notes": [["NoteC8", 8]]}', 'expected {"bpm": n, "notes"'),
            ("beep.json", '{"bpm": 100, "notes": [], "name": "beep"}', 'expected {"bpm": n, "notes"'),
            ("beep.json", '[100, [["NoteC8", 8]]]', 'expected {"bpm": n, "notes"'),
            ("beep.json", '{"bpm": 100, "notes": [["NoteX", 8]]}', 'invalid note ["NoteX", 8]'),
            ("beep.json", '{"bpm": 100, "notes": [["NoteC8", 1.5]]}', "invalid note"),
            ("beep.json", '{"bpm": 100, "notes": []}', "needs a length"),
            ("beep.json", '{"bpm": 5, "notes": [["NoteC8", 8]]}', "the tempo 5 must be"),
            ("my-song.json", FILES["beep.json"], "must be named <C++ identifier>.json"),
            ("__order__.json", '{"melodies": ["beep"], "sound": []}', 'expected {"melodies": [names]'),
            ("__order__.json", '{"melodies": "beep"}', 'expected {"melodies": [names]'),
            ("__order__.json", '{"melodies": [1]}', 'expected {"melodies": [names]'),
        ],
    )
    def test_rejects_files_it_cannot_handle(self, root, file_name, text, message):
        (root / path(file_name)).write_text(text)
        with pytest.raises(ms.MelodySourceError, match=re.escape(message)) as error:
            ms.load(root)
        if file_name == "beep.json":
            assert path("beep.json").as_posix() in str(error.value)

    def test_ignores_files_that_are_not_json(self, root):
        (root / path("notes.txt")).write_text("not a melody")
        (root / path("old.h")).write_text("// not a melody either")
        assert names_of(ms.load(root)) == NAMES

    def test_finds_references_outside_the_melody_files(self, root):
        app = root / "lib" / "app.cpp"
        app.write_text("void f() { play(tune); /* beep */ }\n")
        assert {"tune": ["lib/app.cpp"]} == ms.find_references(ms.load(root))


class TestGenerate:
    def test_file(self):
        assert '{\n  "bpm": 90,\n  "notes": [\n    ["NoteE4", 3],\n    ["NotePause", 1]\n  ]\n}\n' == ms.generate_file(
            90, [("NoteE4", 3), (ms.PAUSE, 1)]
        )

    def test_file_is_json(self):
        text = ms.generate_file(90, [("NoteE4", 3), ("NoteE4", 1)])
        assert {"bpm": 90, "notes": [["NoteE4", 4]]} == json.loads(text)
        assert {"bpm": 90, "notes": []} == json.loads(ms.generate_file(90, []))

    def test_order(self):
        assert NAMES == json.loads(ms.generate_order(NAMES))

    def test_enums(self):
        text = ms.generate_enums(NAMES)
        assert "enum MelodyType\n{\n    beep,\n    tune,\n    melody_count,\n};" in text
        assert "enum OtherSound\n{\n    started,\n    sound_count,\n};" in text

    def test_all(self):
        text = ms.generate_all({"melodies": [("beep", 100, [("NoteC8", 300)])], "sounds": [("started", 120, [])]})
        assert "PROGMEM const Note beep_notes[] = {\n    {NoteC8, 255},\n    {NoteC8, 45},\n    end_of_melody,\n};" in text
        assert "PROGMEM const Note started_notes[] = {\n    end_of_melody,\n};" in text
        assert "PROGMEM const Melody melodies[] = {\n    {beep_notes, BPM(100)},\n};" in text
        assert "PROGMEM const Melody sounds[] = {\n    {started_notes, BPM(120)},\n};" in text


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
        assert [["NoteC4", 5], ["NoteD4", 1], [ms.PAUSE, 1]] == json.loads(changes[path("tune.json")])["notes"]
        assert "    {NoteC4, 5},\n    {NoteD4, 1},\n    {NotePause, 1},\n    end_of_melody,\n};\n" in changes[ms.ALL_PATH]

    def test_merged_notes_do_not_count_as_a_change(self, root):
        """A file written with touching notes of the same tone is kept as written."""
        file = root / path("beep.json")
        file.write_text(file.read_text().replace('["NoteC8", 8]', '["NoteC8", 5], ["NoteC8", 3]'))
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["notes"] = [["NoteC8", 8], [ms.PAUSE, 8]]
        assert {} == ms.apply(source, model)

    def test_changed_notes_rewrite_that_file_and_the_code(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "tune")["notes"] = [["NoteC4", 4], [ms.PAUSE, 4]]
        changes = ms.apply(source, model)
        assert {path("tune.json"), ms.ALL_PATH} == set(changes)
        assert ms.generate_file(140, [("NoteC4", 4), (ms.PAUSE, 4)]) == changes[path("tune.json")]
        assert "tune_notes[] = {\n    {NoteC4, 4},\n    {NotePause, 4},\n    end_of_melody," in changes[ms.ALL_PATH]

    def test_changed_tempo_rewrites_that_file_and_the_table(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "tune")["bpm"] = 90
        changes = ms.apply(source, model)
        assert {path("tune.json"), ms.ALL_PATH} == set(changes)
        assert {"bpm": 90, "notes": json.loads(FILES["tune.json"])["notes"]} == json.loads(changes[path("tune.json")])
        assert "{tune_notes, BPM(90)}," in changes[ms.ALL_PATH]

    def test_rename_moves_the_file_and_keeps_it_as_written(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "tune")["enum"] = "song"
        changes = ms.apply(source, model)
        assert FILES["tune.json"] == changes[path("song.json")]
        assert changes[path("tune.json")] is None
        assert {"melodies": ["beep", "song"], "sounds": ["started"]} == json.loads(changes[ms.ORDER_PATH])
        assert "    beep,\n    song,\n    melody_count," in changes[ms.ENUMS_PATH]
        assert "{song_notes, BPM(140)}" in changes[ms.ALL_PATH] and "tune" not in changes[ms.ALL_PATH]
        assert 5 == len(changes)

    def test_new_melody_gets_a_file_and_is_listed(self, root):
        source = ms.load(root)
        model = model_of(source)
        model["melodies"].append({"enum": "alarm", "source": None, "bpm": 90, "notes": [["NoteE4", 3]]})
        changes = ms.apply(source, model)
        assert ms.generate_file(90, [("NoteE4", 3)]) == changes[path("alarm.json")]
        names = {"melodies": ["beep", "tune", "alarm"], "sounds": ["started"]}
        assert ms.generate_order(names) == changes[ms.ORDER_PATH]
        assert ms.generate_enums(names) == changes[ms.ENUMS_PATH]
        assert "{alarm_notes, BPM(90)}" in changes[ms.ALL_PATH]
        assert 4 == len(changes)

    def test_delete_removes_the_file_and_its_name(self, root):
        source = ms.load(root)
        model = model_of(source)
        model["melodies"] = [m for m in model["melodies"] if m["enum"] != "beep"]
        changes = ms.apply(source, model)
        assert changes[path("beep.json")] is None
        for generated in (ms.ORDER_PATH, ms.ENUMS_PATH, ms.ALL_PATH):
            assert "beep" not in changes[generated]
        assert 4 == len(changes)

    def test_delete_all_of_a_group_and_add_new(self, root):
        source = ms.load(root)
        model = model_of(source)
        model["sounds"] = [{"enum": "done", "source": None, "bpm": 120, "notes": [["NoteC8", 2]]}]
        changes = ms.apply(source, model)
        assert changes[path("started.json")] is None
        assert ms.generate_file(120, [("NoteC8", 2)]) == changes[path("done.json")]
        assert "enum OtherSound\n{\n    done,\n    sound_count," in changes[ms.ENUMS_PATH]

    def test_reorder_changes_only_the_order_and_the_code(self, root):
        source = ms.load(root)
        model = model_of(source)
        model["melodies"].reverse()
        changes = ms.apply(source, model)
        assert {ms.ORDER_PATH, ms.ENUMS_PATH, ms.ALL_PATH} == set(changes)
        assert "    tune,\n    beep,\n    melody_count," in changes[ms.ENUMS_PATH]

    def test_order_file_is_kept_as_written_when_the_order_is_the_same(self, root):
        (root / ms.ORDER_PATH).write_text(json.dumps(NAMES) + "\n")
        source = ms.load(root)
        assert {} == ms.apply(source, model_of(source))

    def test_swapping_two_names_deletes_nothing(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["enum"] = "tmp"
        melody(model, "tune")["enum"] = "beep"
        melody(model, "tmp")["enum"] = "tune"
        changes = ms.apply(source, model)
        assert None not in changes.values()
        assert FILES["beep.json"] == changes[path("tune.json")]
        assert FILES["tune.json"] == changes[path("beep.json")]

    def test_long_notes_are_split(self, root):
        source = ms.load(root)
        model = model_of(source)
        # Fast enough that 255 beats stay within what the buzzer can wait for
        melody(model, "beep").update(bpm=300, notes=[["NoteC8", 300], [ms.PAUSE, 1]])
        changes = ms.apply(source, model)
        assert '["NoteC8", 255],\n    ["NoteC8", 45],\n    ["NotePause", 1]\n' in changes[path("beep.json")]
        assert "{NoteC8, 255},\n    {NoteC8, 45},\n    {NotePause, 1}," in changes[ms.ALL_PATH]

    def test_a_melody_can_have_a_thousand_notes_with_pauses(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["notes"] = [["NoteC4", 1], [ms.PAUSE, 1], ["NoteD4", 1], [ms.PAUSE, 1]] * 500
        ms.write(source, ms.apply(source, model))
        assert 2000 == len(ms.load(root).by_name["beep"].notes)

    def test_diff_shows_new_and_deleted_files_before_the_generated_ones(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "tune")["enum"] = "song"
        diff = ms.diff(source, ms.apply(source, model))
        assert f"--- /dev/null\n+++ b/{path('song.json').as_posix()}\n" in diff
        assert f"--- a/{path('tune.json').as_posix()}\n+++ /dev/null\n" in diff
        assert diff.index("tune.json") < diff.index("__order__.json") < diff.index("__all__.h")


class TestWrite:
    def test_writes_and_deletes_files(self, root):
        source = ms.load(root)
        model = model_of(source)
        melody(model, "tune")["enum"] = "song"
        model["melodies"].append({"enum": "alarm", "source": None, "bpm": 90, "notes": [["NoteE4", 3]]})
        written, deleted = ms.write(source, ms.apply(source, model))
        expected = ("alarm.json", "song.json", "__order__.json", "__all__.h", "__enums__.h")
        assert [path(n).as_posix() for n in expected] == written
        assert [path("tune.json").as_posix()] == deleted
        after = ms.load(root)
        assert {"melodies": ["beep", "song", "alarm"], "sounds": ["started"]} == names_of(after)
        assert source.by_name["tune"].notes == after.by_name["song"].notes
        assert {} == ms.apply(after, model_of(after))

    def test_keeps_crlf_line_endings(self, root):
        file = root / path("beep.json")
        file.write_bytes(file.read_bytes().replace(b"\n", b"\r\n"))
        source = ms.load(root)
        model = model_of(source)
        melody(model, "beep")["notes"] = [["NoteC4", 1], [ms.PAUSE, 1]]
        ms.write(source, ms.apply(source, model))
        data = file.read_bytes()
        assert b'["NoteC4", 1],\r\n' in data and b"\n" not in data.replace(b"\r\n", b"")

    @pytest.mark.skipif(not HAS_GXX, reason="g++ not available")
    def test_generated_code_compiles(self, root):
        cpp = root / ms.CPP_PATH
        subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-fsyntax-only", str(cpp)], check=True)


class TestValidation:
    @pytest.mark.parametrize(
        "change, message",
        [
            (dict(enum="2fast"), "not a valid C++ identifier"),
            (dict(enum="tune"), "used more than once"),
            (dict(enum="started"), "used more than once"),
            (dict(enum="Tune"), "differ only in case"),
            (dict(enum="_secret"), "starts with _"),
            (dict(enum="__order__"), "starts with _"),
            (dict(enum="tune_notes"), "clashes with the notes of tune"),
            (dict(enum="melody_count"), "already used for something else"),
            (dict(enum="MelodyType"), "already used for something else"),
            (dict(enum="melodies"), "already used for something else"),
            (dict(enum="NoteC4"), "already used for something else"),
            (dict(enum="delete"), "already used for something else"),
            (dict(enum="BPM"), "already used for something else"),
            (dict(enum="pick_melody"), "already used for something else"),
            (dict(notes=[]), "needs a length"),
            (dict(notes=[["NoteX", 1]]), "invalid note"),
            (dict(notes=[["NoteC4", -1]]), "invalid note"),
            (dict(notes=[["NoteC4", 1], ["NoteD4", 1]] * (ms.MAX_ENTRIES // 2 + 1)), "more than fits in the flash"),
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

    def test_too_many_melodies(self, root):
        source = ms.load(root)
        model = model_of(source)
        beep = melody(model, "beep")
        model["melodies"] = [dict(beep, enum=f"m{i}", source=None) for i in range(ms.MAX_MELODIES + 1)]
        with pytest.raises(ms.ValidationError, match=f"at most {ms.MAX_MELODIES}"):
            ms.apply(source, model)


DUMP = textwrap.dedent("""\
    #include <cstdio>
    #include "melody.h"

    static void dump(Melody m)
    {
        printf("%u", (unsigned)m.beat_ms);
        for (const Note *n = m.notes; !is_end_of_melody(n); n++)
            printf(" %d:%u", (int)n->pitch, (unsigned)n->beats);
        printf("\\n");
    }

    int main()
    {
        for (int i = 0; i < melody_count; i++) dump(get_melody((MelodyType)i));
        for (int i = 0; i < sound_count; i++) dump(get_other_sound((OtherSound)i));
    }
""")


class TestProject:
    """Against the real melody files of this repository."""

    def test_generated_files_are_up_to_date(self):
        source = ms.load(PROJECT_ROOT)
        changes = ms.apply(source, model_of(source))
        assert {} == changes, "Run scripts/melody_source.py to update " + ", ".join(p.name for p in changes)

    @pytest.mark.skipif(not HAS_GXX, reason="g++ not available")
    def test_the_firmware_plays_the_melody_files(self, tmp_path):
        program = tmp_path / "dump.cpp"
        program.write_text(DUMP)
        binary = tmp_path / "dump"
        folder = PROJECT_ROOT / ms.MELODY_DIR
        command = ["g++", "-std=c++17", "-I", str(folder), str(program), str(PROJECT_ROOT / ms.CPP_PATH), "-o", str(binary)]
        subprocess.run(command, check=True)
        output = subprocess.run([str(binary)], check=True, capture_output=True, text=True).stdout.splitlines()

        source = ms.load(PROJECT_ROOT)
        expected = []
        for group in ms.GROUPS:
            for m in source.melodies[group.key]:
                notes = " ".join(f"{source.tones[tone]}:{beats}" for tone, beats in ms.normalize(m.notes))
                expected.append(f"{ms.beat_ms(m.bpm)} {notes}".rstrip())
        assert expected == output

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
