"""Read and rewrite the melodies in lib/platform-independent/melodies/.

Used by the melody editor (melody-editor.py). Run on its own, it brings the
generated files up to date after adding, deleting or editing melody files by
hand.

Each melody is a file of its own, melodies/<name>.h:

    #pragma once
    #include "__init__.h"

    constexpr uint16_t name_beat_ms = BPM(120);

    PROGMEM const Note name_notes[] = {
        {NoteC6, 4},
        ...
        end_of_melody,
    };

Two files are made from them: melodies/__enums__.h has the MelodyType and
OtherSound enums (included by melody.h), and melodies/__all__.h includes every
melody file and defines the tables that melody.cpp reads. __enums__.h also
keeps the order: a melody file that is not in it yet is added at the end of
MelodyType, and a name whose file is gone is dropped.

Loading gives every melody as a list of (tone_name, beats). Applying an edited
set of melodies writes only the files that changed: a melody whose notes are
the same as on disk keeps its file as it was written, comments and macros
included.
"""

import difflib
import hashlib
import re
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

from melody_parser import parse_note_arrays, parse_tone_enum, run_preprocessor

MELODY_DIR = Path("lib") / "platform-independent"
CPP_PATH = MELODY_DIR / "melody.cpp"
H_PATH = MELODY_DIR / "melody.h"
FOLDER = MELODY_DIR / "melodies"
ENUMS_PATH = FOLDER / "__enums__.h"
ALL_PATH = FOLDER / "__all__.h"

PAUSE = "NotePause"
MAX_BEATS = 255  # Note::beats is a uint8_t
# Buzzer::note_index is a uint8_t, and the end_of_melody entry needs an index too
MAX_ENTRIES = 255
# Tempos in quarter notes (4 Note::beats) per minute, written as BPM(n)
MIN_BPM = 10
MAX_BPM = 500
DEFAULT_BPM = 120  # for new melodies
# The buzzer counts a time more than this far ahead as already passed
MAX_ENTRY_MS = 32767


def beat_ms(bpm):
    """Length in ms of one Note::beats at `bpm`, rounded like BPM() in melody.h."""
    return (60000 // 4 + bpm // 2) // bpm


@dataclass(frozen=True)
class Group:
    key: str  # used in the JSON model
    label: str
    enum: str  # in __enums__.h
    count: str  # the enum's last entry, the number of melodies
    table: str  # in __all__.h
    comment: str  # above the enum


GROUPS = (
    Group(
        "melodies",
        "Melodies",
        "MelodyType",
        "melody_count",
        "melodies",
        "// The melodies to choose from. The device saves the chosen one by its\n// position here.",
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
    "Tone",
    "Melody",
    "BPM",
    "STACCATO",
    "end_of_melody",
    "read_note",
    "read_melody",
    "get_melody",
    "get_other_sound",
    "is_end_of_melody",
    "PROGMEM",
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


@dataclass(frozen=True)
class Span:
    start: int
    end: int


@dataclass
class MelodyFile:
    path: Path  # relative to the project root
    name: str
    bpm: int
    notes: list  # [(tone_name, beats)], without end_of_melody
    name_spans: list  # of the name in <name>_beat_ms and <name>_notes
    bpm_span: Span  # of the number in BPM(n)


@dataclass
class Source:
    root: Path
    texts: dict  # path -> text with \n line endings, of every file read
    crlf: dict  # path -> whether the file had \r\n line endings
    tones: dict  # tone name -> frequency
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


def find_closing_brace(blanked, open_index):
    depth = 0
    for i in range(open_index, len(blanked)):
        if blanked[i] == "{":
            depth += 1
        elif blanked[i] == "}":
            depth -= 1
            if depth == 0:
                return i
    raise MelodySourceError(f"Unbalanced braces from offset {open_index}")


def find_enum(text, group):
    """The names in an enum of __enums__.h, without its count entry."""
    blanked = blank_comments(text)
    m = re.search(r"\benum[ \t]+" + group.enum + r"\s*\{", blanked)
    if m is None:
        return []
    close = find_closing_brace(blanked, m.end() - 1)
    entries = [e.strip() for e in blanked[m.end() : close].split(",")]
    return [e for e in entries if e and e != group.count]


TEMPO_RE = re.compile(r"\bconstexpr\s+uint16_t\s+(\w+)_beat_ms\s*=\s*BPM\s*\(\s*(\d+)\s*\)\s*;")
NOTES_RE = re.compile(r"\bconst\s+Note\s+(\w+)_notes\s*\[\s*\]\s*=\s*\{")


def parse_melody_file(path, text, name):
    """The tempo of a melody file, and where its name and tempo are in it."""
    where = path.as_posix()
    blanked = blank_comments(text)
    tempo = TEMPO_RE.search(blanked)
    notes = NOTES_RE.search(blanked)
    if tempo is None:
        raise MelodySourceError(f"{where}: expected `constexpr uint16_t {name}_beat_ms = BPM(n);`")
    if notes is None:
        raise MelodySourceError(f"{where}: expected `PROGMEM const Note {name}_notes[] = {{...}};`")
    for found in (tempo, notes):
        if found.group(1) != name:
            raise MelodySourceError(f"{where}: expected names starting with {name}_, found {found.group(1)}_")
    close = find_closing_brace(blanked, notes.end() - 1)
    if not blanked[notes.end() : close].rstrip(" \t\n,").endswith("end_of_melody"):
        raise MelodySourceError(f"{where}: {name}_notes[] must end with end_of_melody")
    name_spans = [Span(m.start(1), m.end(1)) for m in (tempo, notes)]
    return int(tempo.group(2)), name_spans, Span(tempo.start(2), tempo.end(2))


def preprocess(root, paths):
    """The melody files as the compiler sees them, with macros like STACCATO(N, D) expanded."""
    with tempfile.TemporaryDirectory() as folder:
        wrapper = Path(folder) / "melodies.cpp"
        wrapper.write_text("".join(f'#include "{(root / path).resolve().as_posix()}"\n' for path in paths))
        # The notes don't need the enums, so a missing __enums__.h can be made again
        stand_in = Path(folder) / ENUMS_PATH.relative_to(MELODY_DIR)
        stand_in.parent.mkdir()
        stand_in.write_text("// Empty stand-in for a missing __enums__.h\n")
        return run_preprocessor(wrapper, [root / MELODY_DIR, Path(folder)])


def load(root):
    """Read the melodies of the project at `root`."""
    root = Path(root)
    texts, crlf = {}, {}

    def read(path):
        raw = (root / path).read_bytes().decode()
        texts[path] = raw.replace("\r\n", "\n")
        crlf[path] = "\r\n" in raw
        return texts[path]

    read(H_PATH)
    read(CPP_PATH)
    for path in (ENUMS_PATH, ALL_PATH):
        if (root / path).is_file():
            read(path)  # to keep the order, and to see whether they are up to date
    tones = parse_tone_enum(root / H_PATH)
    if PAUSE not in tones:
        raise MelodySourceError(f"enum Tone in melody.h has no {PAUSE}")

    # Every file that is not a __*__.h file is a melody, named after the file
    files = sorted(p.stem for p in (root / FOLDER).glob("*.h") if not p.name.startswith("__"))
    for name in files:
        if not IDENTIFIER.match(name):
            raise MelodySourceError(f"{(FOLDER / name).as_posix()}.h: a melody file must be named <C++ identifier>.h")

    # In the order of __enums__.h, with new files at the end of the first group
    names, listed = {}, set()
    for group in GROUPS:
        in_enum = find_enum(texts[ENUMS_PATH], group) if ENUMS_PATH in texts else []
        names[group.key] = [n for n in in_enum if n in files and n not in listed]
        listed.update(names[group.key])
    names[GROUPS[0].key] += [n for n in files if n not in listed]

    headers = {}
    for group in GROUPS:
        headers[group.key] = []
        for name in names[group.key]:
            path = FOLDER / f"{name}.h"
            headers[group.key].append((path, name, parse_melody_file(path, read(path), name)))

    paths = [path for group in GROUPS for path, _, _ in headers[group.key]]
    preprocessed = preprocess(root, paths) if paths else ""
    if preprocessed is None:
        raise MelodySourceError(
            "Could not run the C preprocessor on the melody files. Install cpp or gcc, and check that they compile."
        )
    arrays = parse_note_arrays(preprocessed)

    melodies = {}
    for group in GROUPS:
        melodies[group.key] = []
        for path, name, (bpm, name_spans, bpm_span) in headers[group.key]:
            entries = arrays.get(f"{name}_notes")
            if entries is None:
                raise MelodySourceError(f"Found no notes in {path.as_posix()}")
            for tone, _ in entries:
                if tone not in tones:
                    raise MelodySourceError(f"{path.as_posix()} uses the unknown tone {tone}")
            end = entries.index((PAUSE, 0)) if (PAUSE, 0) in entries else len(entries)
            melodies[group.key].append(MelodyFile(path, name, bpm, entries[:end], name_spans, bpm_span))

    return Source(root, texts, crlf, tones, melodies)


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
                    {"enum": m.name, "bpm": m.bpm, "file": m.path.as_posix(), "notes": [list(n) for n in m.notes]}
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
        "maxBeats": MAX_BEATS,
        "maxEntries": MAX_ENTRIES,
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
            {"enum": m.name, "source": m.name, "bpm": m.bpm, "notes": [list(n) for n in m.notes]}
            for m in source.melodies[group.key]
        ]
        for group in GROUPS
    }


def normalize(notes):
    """Drop empty entries, merge adjacent entries of the same tone and split entries over MAX_BEATS.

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
    result = []
    for tone, beats in merged:
        while beats > MAX_BEATS:
            result.append((tone, MAX_BEATS))
            beats -= MAX_BEATS
        result.append((tone, beats))
    return result


def generate_file(name, bpm, notes):
    """The file of one melody."""
    lines = [
        "#pragma once",
        '#include "__init__.h"',
        "",
        f"constexpr uint16_t {name}_beat_ms = BPM({bpm});",
        "",
        f"PROGMEM const Note {name}_notes[] = {{",
    ]
    lines += [f"    {{{tone}, {beats}}}," for tone, beats in normalize(notes)]
    lines += ["    end_of_melody,", "};"]
    return "\n".join(lines) + "\n"


def generate_all(names):
    """__all__.h for {group key: [melody name]}."""
    lines = [
        "// Made by scripts/melody_source.py from the melody files. Do not edit: run",
        "// that script instead (the melody editor does it when saving).",
        "",
    ]
    lines += [f'#include "{name}.h"' for group in GROUPS for name in names[group.key]]
    for group in GROUPS:
        lines += ["", f"// In the order of {group.enum}", f"PROGMEM const Melody {group.table}[] = {{"]
        lines += [f"    {{{name}_notes, {name}_beat_ms}}," for name in names[group.key]]
        lines.append("};")
    return "\n".join(lines) + "\n"


def generate_enums(names):
    """__enums__.h for {group key: [melody name]}."""
    lines = [
        "// Made by scripts/melody_source.py from the melody files. Do not edit: run",
        "// that script instead (the melody editor does it when saving). It keeps the",
        "// order here, adds new melody files at the end of MelodyType and drops the",
        "// names whose file is gone.",
        "#pragma once",
    ]
    for group in GROUPS:
        lines += ["", group.comment, f"enum {group.enum}", "{"]
        lines += [f"    {name}," for name in names[group.key]]
        lines += [f"    {group.count},", "};"]
    return "\n".join(lines) + "\n"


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
        for index, item in enumerate(items):
            where = f"{group.label} #{index + 1}"
            if not isinstance(item, dict):
                raise ValidationError([f"{where}: expected an object"])
            name, origin, raw_notes, bpm = (item.get(k) for k in ("enum", "source", "notes", "bpm"))
            if not isinstance(name, str) or not IDENTIFIER.match(name):
                errors.append(f"{where}: the name {name!r} is not a valid C++ identifier")
            if not (isinstance(bpm, int) and not isinstance(bpm, bool) and MIN_BPM <= bpm <= MAX_BPM):
                errors.append(f"{where}: the tempo {bpm!r} must be a whole number of BPM from {MIN_BPM} to {MAX_BPM}")
            if origin is not None and origin not in known:
                errors.append(f"{where}: unknown source melody {origin!r}")
            notes = []
            if not isinstance(raw_notes, list):
                errors.append(f"{where}: missing its notes")
                raw_notes = []
            for entry in raw_notes:
                ok = (
                    isinstance(entry, (list, tuple))
                    and len(entry) == 2
                    and entry[0] in source.tones
                    and isinstance(entry[1], int)
                    and not isinstance(entry[1], bool)
                    and entry[1] >= 0
                )
                if not ok:
                    errors.append(f"{where}: invalid note {entry!r}")
                    continue
                notes.append((entry[0], entry[1]))
            normalized = normalize(notes)
            label = name if isinstance(name, str) else where
            if not normalized:
                errors.append(f"{label}: a melody needs a length (at least one note or pause)")
            if len(normalized) > MAX_ENTRIES:
                errors.append(
                    f"{label}: {len(normalized)} notes and pauses is more than the buzzer can index ({MAX_ENTRIES})"
                )
            if isinstance(bpm, int) and MIN_BPM <= bpm <= MAX_BPM and normalized:
                longest = max(beats for _, beats in normalized)
                if longest * beat_ms(bpm) > MAX_ENTRY_MS:
                    errors.append(
                        f"{label}: a note or pause of {longest} beats is longer than the buzzer can wait for"
                        f" ({MAX_ENTRY_MS / 1000:.1f} s) at {bpm} BPM"
                    )
            melodies.append(Melody(name, origin, notes, bpm))
        groups[group.key] = melodies
    if errors:
        raise ValidationError(errors)

    # A name is an enum value and the start of two more names, all in the
    # global namespace, and a file name
    all_melodies = [m for g in GROUPS for m in groups[g.key]]
    reserved = (
        CPP_KEYWORDS
        | OTHER_NAMES
        | set(source.tones)
        | {g.enum for g in GROUPS}
        | {g.count for g in GROUPS}
        | {g.table for g in GROUPS}
    )
    derived = {f"{m.enum}_{suffix}": m.enum for m in all_melodies for suffix in ("notes", "beat_ms")}
    seen = {}
    for melody in all_melodies:
        name = melody.enum
        if name.startswith("_"):
            errors.append(f"The name {name} starts with _, which is kept for the files that are not melodies")
        elif name in reserved:
            errors.append(f"The name {name} is already used for something else in melody.h/melody.cpp")
        elif name in derived:
            errors.append(f"The name {name} clashes with the array or tempo of {derived[name]}")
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


def apply_edits(text, edits):
    """Apply (Span, replacement) edits that do not overlap."""
    for span, replacement in sorted(edits, key=lambda e: e[0].start, reverse=True):
        text = text[: span.start] + replacement + text[span.end :]
    return text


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
            path = FOLDER / f"{melody.enum}.h"
            if origin is None or normalize(melody.notes) != normalize(origin.notes):
                text = generate_file(melody.enum, melody.bpm, melody.notes)
            else:
                # Same notes: keep the file as written, comments and all
                edits = []
                if melody.bpm != origin.bpm:
                    edits.append((origin.bpm_span, str(melody.bpm)))
                if melody.enum != origin.name:
                    edits += [(span, melody.enum) for span in origin.name_spans]
                text = apply_edits(source.texts[origin.path], edits)
            changes[path] = text

    names = {g.key: [m.enum for m in groups[g.key]] for g in GROUPS}
    changes[ENUMS_PATH] = generate_enums(names)
    changes[ALL_PATH] = generate_all(names)

    # Melodies that were deleted, or renamed to another file
    for melody in known.values():
        changes.setdefault(melody.path, None)
    return {path: text for path, text in changes.items() if text != source.texts.get(path)}


def diff(source, changes):
    chunks = []
    for path in sorted(changes, key=Path.as_posix):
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
    for path in sorted(changes, key=Path.as_posix):
        text = changes[path]
        if text is None:
            continue
        crlf = source.crlf.get(path, source.crlf[H_PATH])
        (source.root / path).write_bytes((text.replace("\n", "\r\n") if crlf else text).encode())
        written.append(path.as_posix())
    for path in sorted(changes, key=Path.as_posix):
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
