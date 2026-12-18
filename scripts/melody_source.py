"""Read and write the melodies in lib/platform-independent/melodies/.

The melodies are kept as JSON, a file each, and the C++ code that the firmware
compiles is made from them. Used by the melody editor (melody-editor.py). Run
on its own, it brings the generated files up to date after editing, adding or
deleting melody files by hand.

melodies/<name>.json is one melody, named after the file. bpm is its tempo in
quarter notes per minute, and notes is a list of [tone, beats]: a name from
enum Tone in melody.h, and a length in sixteenth notes (NotePause for a rest):

    {
      "bpm": 120,
      "notes": [
        ["NoteC6", 4],
        ["NotePause", 2]
      ]
    }

Notes that play together, a chord, are one entry with a list of tones, from
the highest down: [["NoteE6", "NoteC6"], 4]. The buzzer plays one tone at a
time, so the firmware plays a chord as an arpeggio, switching between its tones
every 20 ms (much faster, each tone lasts only a few periods, and the chord
sounds like another, lower note). The melody editor plays it the same way.

melodies/__order__.json lists the names of the melodies and of the sound cues,
in the order of the enums. The device saves the chosen melody by its position,
so the order matters. A melody file that is not listed is added at the end of
the melodies, and a name whose file is gone is dropped.

Two files are made from them: melodies/__enums__.h has the MelodyType and
OtherSound enums (included by melody.h), and melodies/__all__.h has the notes
of every melody and the tables that melody.cpp reads. They are committed, so
that building the firmware needs no Python; a test checks that they are up to
date. In the application, the notes have a space of their own at the end of the
flash, set in platformio.ini, and the build fails if they don't fit in it.

Applying an edited set of melodies writes only the files that changed: a
melody whose notes and tempo are the same as on disk keeps its file as it was
written, also when it is renamed.
"""

import difflib
import hashlib
import json
import re
import sys
from dataclasses import dataclass
from pathlib import Path

MELODY_DIR = Path("lib") / "platform-independent"
CPP_PATH = MELODY_DIR / "melody.cpp"
H_PATH = MELODY_DIR / "melody.h"
FOLDER = MELODY_DIR / "melodies"
ORDER_PATH = FOLDER / "__order__.json"
ENUMS_PATH = FOLDER / "__enums__.h"
ALL_PATH = FOLDER / "__all__.h"
SUFFIX = ".json"

PAUSE = "NotePause"
# A StoredNote has 2 bits for its beats, and 6 for its tone
MAX_STORED_BEATS = 4
MAX_TONES = 64  # in one melody, with the pause
# Tones in one chord: the buzzer switches between them, so each gets a share of
# the time. The firmware has room for two (Note::chord_pitch).
MAX_CHORD_TONES = 2
# Each StoredNote takes a byte of the 28 kB of flash, and the code needs most of
# it. This many wouldn't fit. Building the firmware tells if fewer do.
MAX_STORED_NOTES = 8000
# Tempos in quarter notes (4 Note::beats) per minute, written as BPM(n)
MIN_BPM = 10
MAX_BPM = 500
DEFAULT_BPM = 120  # for new melodies
# The device saves which melodies a ringing timer picks from as a bit each in
# 16 bits, with one bit left over to tell an unwritten setting apart
MAX_MELODIES = 15


def beat_ms(bpm):
    """Length in ms of one Note::beats at `bpm`, rounded like BPM() in melody.h."""
    return (60000 // 4 + bpm // 2) // bpm


@dataclass(frozen=True)
class Group:
    key: str  # in the JSON model and in __order__.json
    label: str
    enum: str  # in __enums__.h
    count: str  # the enum's last entry, the number of melodies
    table: str  # in __all__.h
    comment: str  # above the enum
    most: int = None  # how many there can be, if that is limited


GROUPS = (
    Group(
        "melodies",
        "Melodies",
        "MelodyType",
        "melody_count",
        "melodies",
        "// The melodies to choose from. The device saves the chosen ones by their\n// positions here.",
        MAX_MELODIES,
    ),
    Group(
        "sounds",
        "Sound cues",
        "OtherSound",
        "sound_count",
        "sounds",
        "// Short sounds that confirm an action. Kept apart from MelodyType so that\n"
        "// they won't show up in the list of selectable melodies.",
    ),
)

CPP_KEYWORDS = set(
    """alignas alignof and and_eq asm auto bitand bitor bool break case catch
    char char8_t char16_t char32_t class compl concept const consteval
    constexpr constinit const_cast continue co_await co_return co_yield
    decltype default delete do double dynamic_cast else enum explicit export
    extern false float for friend goto if inline int long mutable namespace
    new noexcept not not_eq nullptr operator or or_eq private protected public
    register reinterpret_cast requires return short signed sizeof static
    static_assert static_cast struct switch template this thread_local throw
    true try typedef typeid typename union unsigned using virtual void
    volatile wchar_t while xor xor_eq""".split()
)
# Names in melody.h/melody.cpp that a melody must not take
OTHER_NAMES = {
    "Note",
    "StoredNote",
    "Tone",
    "Melody",
    "BPM",
    "read_note",
    "read_melody",
    "get_melody",
    "get_other_sound",
    "MelodySet",
    "all_melodies",
    "melody_set_of",
    "pick_melody",
    "PROGMEM",
    "MELODY_DATA",
    "MELODIES_START",
    "MELODIES_END",
    "pgm_read_word_near",
    "pgm_read_byte_near",
}

IDENTIFIER = re.compile(r"[A-Za-z_]\w*\Z")


class MelodySourceError(Exception):
    """The melody files are not in a shape this module understands."""


class ValidationError(Exception):
    """The edited melodies cannot be written."""

    def __init__(self, errors):
        super().__init__("\n".join(errors))
        self.errors = errors


@dataclass
class MelodyFile:
    path: Path  # relative to the project root
    name: str
    bpm: int
    notes: list  # [(tone_name, beats)]


@dataclass
class Source:
    root: Path
    texts: dict  # path -> text with \n line endings, of every file read
    crlf: dict  # path -> whether the file had \r\n line endings
    tones: dict  # tone name -> frequency
    order: dict  # group key -> [name], as __order__.json has it, or None without one
    melodies: dict  # group key -> [MelodyFile], in order

    @property
    def by_name(self):
        return {m.name: m for group in self.melodies.values() for m in group}

    @property
    def version(self):
        digest = hashlib.sha256()
        for path in sorted(self.texts):
            digest.update(path.as_posix().encode() + b"\0" + self.texts[path].encode() + b"\0")
        return digest.hexdigest()[:16]


def blank_comments(text):
    """Replace comments (and string literals) with spaces, keeping offsets."""

    def blank(m):
        return re.sub(r"[^\n]", " ", m.group(0))

    return re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"', blank, text, flags=re.DOTALL)


def parse_tones(text):
    """The names and frequencies in enum Tone of melody.h."""
    m = re.search(r"\benum\s+Tone\s*\{(.*?)\}", blank_comments(text), re.DOTALL)
    if m is None:
        raise MelodySourceError(f"{H_PATH.as_posix()} has no enum Tone")
    return {name: int(value) for name, value in re.findall(r"(\w+)\s*=\s*(\d+)", m.group(1))}


def show(value):
    return json.dumps(value, default=repr)


def parse_tone(value, tones):
    """The tone of a note: a tone name, or a chord as a tuple of names from high to low.

    None if `value` is neither. A chord is a list of 2 to MAX_CHORD_TONES
    different tones, in any order.
    """
    if isinstance(value, str):
        return value if value in tones else None
    if not isinstance(value, (list, tuple)) or not 2 <= len(value) <= MAX_CHORD_TONES:
        return None
    if not all(isinstance(t, str) and t in tones and t != PAUSE for t in value) or len(set(value)) != len(value):
        return None
    return tuple(sorted(value, key=lambda t: (-tones[t], t)))


def normalize(notes):
    """Drop empty entries and merge adjacent entries of the same tone (or chord).

    Two touching notes of the same tone sound like one long note on the buzzer.
    """
    merged = []
    for tone, beats in notes:
        if beats == 0:
            continue
        if merged and merged[-1][0] == tone:
            merged[-1] = (tone, merged[-1][1] + beats)
        else:
            merged.append((tone, beats))
    return merged


def stored_notes(notes):
    """The notes as the flash has them, with those over MAX_STORED_BEATS split into several."""
    result = []
    for tone, beats in normalize(notes):
        while beats > MAX_STORED_BEATS:
            result.append((tone, MAX_STORED_BEATS))
            beats -= MAX_STORED_BEATS
        result.append((tone, beats))
    return result


def check_melody(label, bpm, raw_notes, tones):
    """Check the tempo and notes of a melody; return (errors, notes as [(tone, beats)])."""
    errors = []
    bpm_ok = isinstance(bpm, int) and not isinstance(bpm, bool) and MIN_BPM <= bpm <= MAX_BPM
    if not bpm_ok:
        errors.append(f"{label}: the tempo {show(bpm)} must be a whole number of BPM from {MIN_BPM} to {MAX_BPM}")
    notes = []
    if not isinstance(raw_notes, list):
        errors.append(f"{label}: missing its notes")
        raw_notes = []
    for entry in raw_notes:
        tone = parse_tone(entry[0], tones) if isinstance(entry, (list, tuple)) and len(entry) == 2 else None
        ok = tone is not None and isinstance(entry[1], int) and not isinstance(entry[1], bool) and entry[1] >= 0
        if not ok:
            chord = "2" if MAX_CHORD_TONES == 2 else f"2 to {MAX_CHORD_TONES}"
            errors.append(
                f"{label}: invalid note {show(entry)}, expected [tone, beats], where tone can also be"
                f" a list of {chord} different tones (a chord)"
            )
            continue
        notes.append((tone, entry[1]))
    stored = stored_notes(notes)
    if not stored:
        errors.append(f"{label}: a melody needs a length (at least one note or pause)")
    if len(stored) > MAX_STORED_NOTES:
        errors.append(f"{label}: the notes take {len(stored)} bytes, more than fits in the flash ({MAX_STORED_NOTES} at most)")
    tone_count = len({tone for tone, _ in stored})
    if tone_count > MAX_TONES:
        errors.append(
            f"{label}: uses {tone_count} different tones and chords with the pause, and a melody can have {MAX_TONES}"
        )
    return errors, notes


def parse_json(path, text):
    try:
        return json.loads(text)
    except json.JSONDecodeError as e:
        raise MelodySourceError(f"{path.as_posix()}: not valid JSON ({e})") from None


def parse_melody_file(path, text, tones):
    data = parse_json(path, text)
    if not isinstance(data, dict) or set(data) != {"bpm", "notes"}:
        raise MelodySourceError(f'{path.as_posix()}: expected {{"bpm": n, "notes": [[tone, beats], ...]}}')
    errors, notes = check_melody(path.as_posix(), data["bpm"], data["notes"], tones)
    if errors:
        raise MelodySourceError("\n".join(errors))
    return MelodyFile(path, path.stem, data["bpm"], notes)


def parse_order(text):
    data = parse_json(ORDER_PATH, text)
    keys = [g.key for g in GROUPS]
    ok = (
        isinstance(data, dict)
        and set(data) <= set(keys)
        and all(isinstance(names, list) and all(isinstance(n, str) for n in names) for names in data.values())
    )
    if not ok:
        raise MelodySourceError(
            f"{ORDER_PATH.as_posix()}: expected {{" + ", ".join(f'"{k}": [names]' for k in keys) + "}"
        )
    return {key: data.get(key, []) for key in keys}


def load(root):
    """Read the melodies of the project at `root`."""
    root = Path(root)
    texts, crlf = {}, {}

    def read(path):
        raw = (root / path).read_bytes().decode()
        texts[path] = raw.replace("\r\n", "\n")
        crlf[path] = "\r\n" in raw
        return texts[path]

    tones = parse_tones(read(H_PATH))
    if PAUSE not in tones:
        raise MelodySourceError(f"enum Tone in melody.h has no {PAUSE}")
    for path in (ENUMS_PATH, ALL_PATH):
        if (root / path).is_file():
            read(path)  # to see whether they are up to date
    order = parse_order(read(ORDER_PATH)) if (root / ORDER_PATH).is_file() else None

    # Every file that is not a __*__ file is a melody, named after the file
    files = sorted(p.stem for p in (root / FOLDER).glob(f"*{SUFFIX}") if not p.name.startswith("__"))
    for name in files:
        if not IDENTIFIER.match(name):
            raise MelodySourceError(
                f"{(FOLDER / name).as_posix()}{SUFFIX}: a melody file must be named <C++ identifier>{SUFFIX}"
            )

    # In the order of __order__.json, with new files at the end of the first group
    names, listed = {}, set()
    for group in GROUPS:
        names[group.key] = [n for n in (order or {}).get(group.key, []) if n in files and n not in listed]
        listed.update(names[group.key])
    names[GROUPS[0].key] += [n for n in files if n not in listed]

    melodies = {}
    for group in GROUPS:
        melodies[group.key] = []
        for name in names[group.key]:
            path = FOLDER / f"{name}{SUFFIX}"
            melodies[group.key].append(parse_melody_file(path, read(path), tones))
    return Source(root, texts, crlf, tones, order, melodies)


def find_references(source):
    """Return {melody name: [files]} for the melody names used outside the melody files."""
    names = list(source.by_name)
    if not names:
        return {}
    pattern = re.compile(r"\b(" + "|".join(map(re.escape, names)) + r")\b")
    folder = (source.root / FOLDER).resolve()
    skip = {(source.root / CPP_PATH).resolve(), (source.root / H_PATH).resolve()}
    references = {}
    for top in ("lib", "src", "test", "simulation/src"):
        for path in sorted((source.root / top).rglob("*")):
            if path.suffix not in (".c", ".cpp", ".h") or not path.is_file():
                continue
            resolved = path.resolve()
            if resolved in skip or folder in resolved.parents:
                continue
            text = blank_comments(path.read_text(errors="replace"))
            for name in sorted(set(pattern.findall(text))):
                references.setdefault(name, []).append(path.relative_to(source.root).as_posix())
    return references


def entries_json(notes):
    """The notes as the melody file has them: [tone, beats], with a list of tones for a chord."""
    return [[list(tone) if isinstance(tone, tuple) else tone, beats] for tone, beats in notes]


def to_json(source):
    """The model that the editor works on."""
    groups = []
    for group in GROUPS:
        groups.append(
            {
                "key": group.key,
                "label": group.label,
                "enum": group.enum,
                "melodies": [
                    {"enum": m.name, "bpm": m.bpm, "file": m.path.as_posix(), "notes": entries_json(m.notes)}
                    for m in source.melodies[group.key]
                ],
            }
        )
    tones = sorted(((f, n) for n, f in source.tones.items() if n != PAUSE))
    return {
        "version": source.version,
        "minBpm": MIN_BPM,
        "maxBpm": MAX_BPM,
        "defaultBpm": DEFAULT_BPM,
        "maxStoredBeats": MAX_STORED_BEATS,
        "maxStoredNotes": MAX_STORED_NOTES,
        "maxChordTones": MAX_CHORD_TONES,
        "pause": PAUSE,
        "tones": [{"name": n, "freq": f} for f, n in tones],
        "folder": FOLDER.as_posix(),
        "groups": groups,
        "references": find_references(source),
    }


def unchanged_model(source):
    """The model for the melodies as they are on disk."""
    return {
        group.key: [
            {"enum": m.name, "source": m.name, "bpm": m.bpm, "notes": entries_json(m.notes)}
            for m in source.melodies[group.key]
        ]
        for group in GROUPS
    }


def generate_file(bpm, notes):
    """The file of one melody, with a note on each line for readable diffs."""
    entries = [f"    [{json.dumps(tone)}, {beats}]" for tone, beats in normalize(notes)]
    body = "[\n" + ",\n".join(entries) + "\n  ]" if entries else "[]"
    return f'{{\n  "bpm": {bpm},\n  "notes": {body}\n}}\n'


def generate_order(names):
    """__order__.json for {group key: [melody name]}."""
    return json.dumps({g.key: names[g.key] for g in GROUPS}, indent=2) + "\n"


def generate_enums(names):
    """__enums__.h for {group key: [melody name]}."""
    lines = [
        f"// Made by scripts/melody_source.py from {ORDER_PATH.name}. Do not edit: change",
        "// that file and run the script instead (the melody editor does it when",
        "// saving).",
        "#pragma once",
    ]
    for group in GROUPS:
        lines += ["", group.comment, f"enum {group.enum}", "{"]
        lines += [f"    {name}," for name in names[group.key]]
        lines += [f"    {group.count},", "};"]
    return "\n".join(lines) + "\n"


def generate_all(melodies):
    """__all__.h for {group key: [(name, bpm, notes)]}."""
    lines = [
        f"// Made by scripts/melody_source.py from the melody files, *{SUFFIX}. Do not",
        "// edit: change those and run the script instead (the melody editor does it",
        "// when saving).",
        "#pragma once",
        '#include "../melody.h"',
        "",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#elif !defined(PROGMEM)",
        "#define PROGMEM",
        "#endif",
        "",
        "// The notes have a space of their own in the flash, from MELODIES_START up",
        "// to MELODIES_END (see platformio.ini), so that changing a melody doesn't",
        "// move the code. Without one, they are with the other PROGMEM data.",
        "#ifdef MELODIES_START",
        '#define MELODY_DATA __attribute__((section(".melodies")))',
        "#else",
        "#define MELODY_DATA PROGMEM",
        "#endif",
    ]
    for group in GROUPS:
        for name, _, notes in melodies[group.key]:
            stored = stored_notes(notes)
            tones = list(dict.fromkeys(tone for tone, _ in stored))
            lines.append("")
            if has_chords(notes):
                # Two at each position: a chord, or a tone and the pause
                lines += ["// The highest tone and the other one of each chord", f"MELODY_DATA const Tone {name}_tones[] = {{"]
                lines += [f"    {', '.join(chord_of(tone))}," for tone in tones]
            else:
                lines += [f"MELODY_DATA const Tone {name}_tones[] = {{"]
                lines += [f"    {tone}," for tone in tones]
            lines += ["};", f"MELODY_DATA const StoredNote {name}_notes[] = {{"]
            lines += [f"    {{{tones.index(tone)}, {beats}}}, // {' + '.join(tones_of(tone))}" for tone, beats in stored]
            lines += ["};"]
    for group in GROUPS:
        lines += ["", f"// In the order of {group.enum}", f"PROGMEM const Melody {group.table}[] = {{"]
        lines += [
            f"    {{{name}_notes, {name}_tones, {len(stored_notes(notes))}, BPM({bpm}), {str(has_chords(notes)).lower()}}},"
            for name, bpm, notes in melodies[group.key]
        ]
        lines.append("};")
    lines += ["", "#ifdef MELODIES_START", "static_assert(MELODIES_START"]
    lines += [
        f"                  + sizeof({name}_tones) + sizeof({name}_notes)"
        for group in GROUPS
        for name, _, _ in melodies[group.key]
    ]
    lines += [
        "              <= MELODIES_END,",
        '              "The melodies don\'t fit in their space: give them more in platformio.ini");',
        "#endif",
    ]
    return "\n".join(lines) + "\n"


def has_chords(notes):
    return any(isinstance(tone, tuple) for tone, _ in notes)


def tones_of(tone):
    """The tone names of a note: one, or those of a chord."""
    return tone if isinstance(tone, tuple) else (tone,)


def chord_of(tone):
    """The tones at a position of a melody with chords: a chord, or the tone and the pause."""
    return tone if isinstance(tone, tuple) else (tone, PAUSE)


@dataclass
class Melody:
    enum: str
    source: str  # the name of the melody it was loaded as, or None if it is new
    notes: list
    bpm: int


def parse_model(source, model):
    """Check the edited melodies sent by the editor: {group key: [melody]}."""
    errors = []
    groups = {}
    known = source.by_name
    for group in GROUPS:
        melodies = []
        items = model.get(group.key)
        if not isinstance(items, list):
            raise ValidationError([f"Missing the list of {group.label.lower()}"])
        if not items:
            errors.append(f"{group.label}: there must be at least one")
        if group.most is not None and len(items) > group.most:
            errors.append(f"{group.label}: there can be at most {group.most}")
        for index, item in enumerate(items):
            where = f"{group.label} #{index + 1}"
            if not isinstance(item, dict):
                raise ValidationError([f"{where}: expected an object"])
            name, origin, raw_notes, bpm = (item.get(k) for k in ("enum", "source", "notes", "bpm"))
            if not isinstance(name, str) or not IDENTIFIER.match(name):
                errors.append(f"{where}: the name {show(name)} is not a valid C++ identifier")
            if origin is not None and origin not in known:
                errors.append(f"{where}: unknown source melody {show(origin)}")
            label = name if isinstance(name, str) else where
            melody_errors, notes = check_melody(label, bpm, raw_notes, source.tones)
            errors += melody_errors
            melodies.append(Melody(name, origin, notes, bpm))
        groups[group.key] = melodies
    if errors:
        raise ValidationError(errors)

    # A name is an enum value and the start of the names of its notes and tones,
    # all in the global namespace, and a file name
    all_melodies = [m for g in GROUPS for m in groups[g.key]]
    reserved = (
        CPP_KEYWORDS
        | OTHER_NAMES
        | set(source.tones)
        | {g.enum for g in GROUPS}
        | {g.count for g in GROUPS}
        | {g.table for g in GROUPS}
    )
    derived = {f"{m.enum}_{part}": f"{part} of {m.enum}" for m in all_melodies for part in ("notes", "tones")}
    seen = {}
    for melody in all_melodies:
        name = melody.enum
        if name.startswith("_"):
            errors.append(f"The name {name} starts with _, which is kept for the files that are not melodies")
        elif name in reserved:
            errors.append(f"The name {name} is already used for something else in melody.h/melody.cpp")
        elif name in derived:
            errors.append(f"The name {name} clashes with the {derived[name]}")
        elif name in seen:
            errors.append(f"The name {name} is used more than once")
        elif name.lower() in {n.lower() for n in seen}:
            other = next(n for n in seen if n.lower() == name.lower())
            errors.append(f"The names {other} and {name} differ only in case, so their files would clash on some systems")
        seen[name] = True
    origins = [m.source for m in all_melodies if m.source is not None]
    for origin in sorted({o for o in origins if origins.count(o) > 1}):
        errors.append(f"More than one melody claims to come from {origin}")
    if errors:
        raise ValidationError(errors)
    return groups


def apply(source, model):
    """Return the changes for the edited melodies: {path: new text, or None to delete the file}.

    Raises ValidationError if the model cannot be written.
    """
    groups = parse_model(source, model)
    known = source.by_name
    changes = {}
    for group in GROUPS:
        for melody in groups[group.key]:
            origin = known.get(melody.source) if melody.source is not None else None
            same = (
                origin is not None
                and melody.bpm == origin.bpm
                and normalize(melody.notes) == normalize(origin.notes)
            )
            # Unchanged, or only renamed: keep the file as written
            text = source.texts[origin.path] if same else generate_file(melody.bpm, melody.notes)
            changes[FOLDER / f"{melody.enum}{SUFFIX}"] = text

    names = {g.key: [m.enum for m in groups[g.key]] for g in GROUPS}
    if names != source.order:
        changes[ORDER_PATH] = generate_order(names)
    changes[ENUMS_PATH] = generate_enums(names)
    changes[ALL_PATH] = generate_all({g.key: [(m.enum, m.bpm, m.notes) for m in groups[g.key]] for g in GROUPS})

    # Melodies that were deleted, or renamed to another file
    for melody in known.values():
        changes.setdefault(melody.path, None)
    return {path: text for path, text in changes.items() if text != source.texts.get(path)}


def sort_key(path):
    """The melody files first, then __order__.json, then the generated files."""
    return (path.suffix != SUFFIX, path.name.startswith("__"), path.as_posix())


def diff(source, changes):
    chunks = []
    for path in sorted(changes, key=sort_key):
        old, new = source.texts.get(path), changes[path]
        chunks += difflib.unified_diff(
            (old or "").splitlines(keepends=True),
            (new or "").splitlines(keepends=True),
            fromfile=f"a/{path.as_posix()}" if old is not None else "/dev/null",
            tofile=f"b/{path.as_posix()}" if new is not None else "/dev/null",
        )
    return "".join(chunks)


def write(source, changes):
    """Write the changes; return the paths (written, deleted)."""
    written, deleted = [], []
    for path in sorted(changes, key=sort_key):
        text = changes[path]
        if text is None:
            continue
        crlf = source.crlf.get(path, source.crlf[H_PATH])
        (source.root / path).write_bytes((text.replace("\n", "\r\n") if crlf else text).encode())
        written.append(path.as_posix())
    for path in sorted(changes, key=sort_key):
        if changes[path] is None:
            (source.root / path).unlink()
            deleted.append(path.as_posix())
    return written, deleted


def main():
    root = Path(__file__).resolve().parent.parent
    try:
        source = load(root)
        written, _ = write(source, apply(source, unchanged_model(source)))
    except (MelodySourceError, ValidationError) as e:
        print(f"Error: {e}", file=sys.stderr)
        return 1
    print("Wrote " + ", ".join(written) if written else "The generated melody files are up to date")
    return 0


if __name__ == "__main__":
    sys.exit(main())
