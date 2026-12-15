"""Read and rewrite the melodies in melody.cpp and melody.h.

Used by the melody editor (melody-editor.py). Loading gives every melody
as a list of (tone_name, beats). Applying an edited set of melodies
regenerates only what changed: an array whose notes and name are the same
as on disk is kept as it was written, comments and macros included.
"""

import difflib
import hashlib
import re
from dataclasses import dataclass
from pathlib import Path

from melody_parser import parse_note_arrays, parse_tone_enum, run_preprocessor

MELODY_DIR = Path("lib") / "platform-independent"
CPP_PATH = MELODY_DIR / "melody.cpp"
H_PATH = MELODY_DIR / "melody.h"

PAUSE = "NotePause"
MAX_BEATS = 255  # Note::beats is a uint8_t
# Tempos in quarter notes (4 Note::beats) per minute, written as BPM(n) in the
# melody tables
MIN_BPM = 10
MAX_BPM = 500
DEFAULT_BPM = 120  # for new melodies
# The buzzer counts a time more than this far ahead as already passed
MAX_ENTRY_MS = 32767


def beat_ms(bpm):
    """Length in ms of one Note::beats at `bpm`, rounded like BPM() in melody.h."""
    return (60000 // 4 + bpm // 2) // bpm
# Buzzer::note_index is a uint8_t, and the end_of_melody entry needs an index too
MAX_ENTRIES = 255


@dataclass(frozen=True)
class Group:
    key: str  # used in the JSON model
    label: str
    enum: str  # enum in melody.h
    table: str  # Melody table in melody.cpp, in the same order as the enum


GROUPS = (
    Group("melodies", "Melodies", "MelodyType", "melodies"),
    Group("sounds", "Sound cues", "OtherSound", "sounds"),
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
    "read_melody",
    "BPM",
    "end_of_melody",
    "read_note",
    "get_melody",
    "get_other_sound",
    "is_end_of_melody",
    "PROGMEM",
    "pgm_read_word_near",
    "pgm_read_byte_near",
    "STACCATO",
}

IDENTIFIER = re.compile(r"[A-Za-z_]\w*\Z")


class MelodySourceError(Exception):
    """melody.cpp or melody.h is not in a shape this module understands."""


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
class Table:
    body: Span  # between the braces
    names: list  # array names
    bpms: list  # their tempos


@dataclass
class Enum:
    body: Span  # between the braces
    names: list  # without the count entry
    count_name: str


@dataclass
class Source:
    root: Path
    cpp_text: str
    h_text: str
    cpp_crlf: bool
    h_crlf: bool
    tones: dict  # tone name -> frequency
    arrays: dict  # array name -> Span in cpp_text, in file order
    notes: dict  # array name -> [(tone_name, beats)], without end_of_melody
    tables: dict  # group key -> Table
    enums: dict  # group key -> Enum

    @property
    def version(self):
        digest = hashlib.sha256()
        digest.update(self.cpp_text.encode())
        digest.update(b"\0")
        digest.update(self.h_text.encode())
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


ARRAY_RE = re.compile(
    r"^[ \t]*(?:PROGMEM[ \t]+)?(?:static[ \t]+)?const[ \t]+Note[ \t]+(\w+)[ \t]*\[[ \t]*\][ \t]*=[ \t]*\{",
    re.MULTILINE,
)


def find_arrays(text):
    """Return {name: Span} of every `const Note name[] = {...};` definition.

    A span covers whole lines: from the start of the definition's line to
    the newline after its `;`.
    """
    blanked = blank_comments(text)
    arrays = {}
    for m in ARRAY_RE.finditer(blanked):
        close = find_closing_brace(blanked, m.end() - 1)
        semicolon = re.compile(r"\s*;").match(blanked, close + 1)
        if semicolon is None:
            raise MelodySourceError(f"Expected ';' after the array {m.group(1)}")
        end = semicolon.end()
        if text.startswith("\n", end):
            end += 1
        arrays[m.group(1)] = Span(m.start(), end)
    return arrays


TABLE_ENTRY_RE = re.compile(r"\{\s*(\w+)\s*,\s*BPM\s*\(\s*(\d+)\s*\)\s*\}")


def find_table(text, name):
    blanked = blank_comments(text)
    m = re.search(
        r"^[ \t]*(?:PROGMEM[ \t]+)?(?:static[ \t]+)?const[ \t]+Melody[ \t]+" + name + r"[ \t]*\[[ \t]*\][ \t]*=[ \t]*\{",
        blanked,
        re.MULTILINE,
    )
    if m is None:
        raise MelodySourceError(f"Could not find the table `const Melody {name}[]` in melody.cpp")
    close = find_closing_brace(blanked, m.end() - 1)
    body = blanked[m.end() : close]
    if TABLE_ENTRY_RE.sub("", body).strip(" \t\n,"):
        raise MelodySourceError(
            f"Cannot handle {name}[] in melody.cpp: only entries like {{fur_elise_melody, BPM(120)}} are supported"
        )
    entries = TABLE_ENTRY_RE.findall(body)
    return m.start(), Table(Span(m.end(), close), [n for n, _ in entries], [int(b) for _, b in entries])


def find_enum(text, name):
    blanked = blank_comments(text)
    m = re.search(r"\benum[ \t]+" + name + r"\s*\{", blanked)
    if m is None:
        raise MelodySourceError(f"Could not find `enum {name}` in melody.h")
    close = find_closing_brace(blanked, m.end() - 1)
    entries = [e.strip() for e in blanked[m.end() : close].split(",")]
    entries = [e for e in entries if e]
    for entry in entries:
        if not IDENTIFIER.match(entry):
            raise MelodySourceError(
                f"Cannot handle the entry `{entry}` in enum {name}: only plain names are supported"
            )
    if not entries:
        raise MelodySourceError(f"enum {name} is empty: expected at least its count entry")
    return Enum(Span(m.end(), close), entries[:-1], entries[-1])


def read_text(path):
    raw = path.read_bytes().decode()
    return raw.replace("\r\n", "\n"), "\r\n" in raw


def load(root):
    """Read the melodies of the project at `root`."""
    root = Path(root)
    cpp_path, h_path = root / CPP_PATH, root / H_PATH
    cpp_text, cpp_crlf = read_text(cpp_path)
    h_text, h_crlf = read_text(h_path)

    tones = parse_tone_enum(h_path)
    if PAUSE not in tones:
        raise MelodySourceError(f"enum Tone in melody.h has no {PAUSE}")

    # Expand macros like STACCATO(N, D) with the real preprocessor
    preprocessed = run_preprocessor(cpp_path, [h_path.parent])
    if preprocessed is None:
        raise MelodySourceError(
            "Could not run the C preprocessor on melody.cpp. Install cpp or gcc and make sure it is on PATH."
        )
    notes = {}
    for name, entries in parse_note_arrays(preprocessed).items():
        for tone, _ in entries:
            if tone not in tones:
                raise MelodySourceError(f"{name} uses the unknown tone {tone}")
        end = entries.index((PAUSE, 0)) if (PAUSE, 0) in entries else len(entries)
        notes[name] = entries[:end]

    arrays = find_arrays(cpp_text)
    tables, enums = {}, {}
    for group in GROUPS:
        _, tables[group.key] = find_table(cpp_text, group.table)
        enums[group.key] = find_enum(h_text, group.enum)
        table_names, enum_names = tables[group.key].names, enums[group.key].names
        if len(table_names) != len(enum_names):
            raise MelodySourceError(
                f"{group.table}[] in melody.cpp has {len(table_names)} entries,"
                f" but enum {group.enum} in melody.h has {len(enum_names)}"
            )
        for name in table_names:
            if name not in arrays or name not in notes:
                raise MelodySourceError(f"{group.table}[] lists {name}, but there is no array by that name")

    return Source(root, cpp_text, h_text, cpp_crlf, h_crlf, tones, arrays, notes, tables, enums)


def find_references(source):
    """Return {enum name: [files]} for the melody names used outside melody.h/.cpp."""
    names = [name for enum in source.enums.values() for name in enum.names]
    if not names:
        return {}
    pattern = re.compile(r"\b(" + "|".join(map(re.escape, names)) + r")\b")
    skip = {(source.root / CPP_PATH).resolve(), (source.root / H_PATH).resolve()}
    references = {}
    for folder in ("lib", "src", "test", "simulation/src"):
        for path in sorted((source.root / folder).rglob("*")):
            if path.suffix not in (".c", ".cpp", ".h") or path.resolve() in skip or not path.is_file():
                continue
            text = blank_comments(path.read_text(errors="replace"))
            for name in sorted(set(pattern.findall(text))):
                references.setdefault(name, []).append(path.relative_to(source.root).as_posix())
    return references


def to_json(source):
    """The model that the editor works on."""
    groups = []
    for group in GROUPS:
        enum, table = source.enums[group.key], source.tables[group.key]
        groups.append(
            {
                "key": group.key,
                "label": group.label,
                "enum": group.enum,
                "melodies": [
                    {"enum": enum_name, "array": array, "bpm": bpm, "notes": [list(n) for n in source.notes[array]]}
                    for enum_name, array, bpm in zip(enum.names, table.names, table.bpms)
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
        "files": {"cpp": CPP_PATH.as_posix(), "h": H_PATH.as_posix()},
        "groups": groups,
        "references": find_references(source),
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


def generate_array(name, notes):
    """C++ code for one melody array, ending with a newline."""
    lines = [f"PROGMEM const Note {name}[] = {{"]
    lines += [f"    {{{tone}, {beats}}}," for tone, beats in normalize(notes)]
    lines += ["    end_of_melody,", "};"]
    return "\n".join(lines) + "\n"


def generate_list_body(old_body, items):
    """New body for a brace list, keeping the comment lines at its top."""
    lines = old_body.split("\n")[1:]
    comments = []
    for line in lines:
        if not line.strip().startswith("//"):
            break
        comments.append(line + "\n")
    return "\n" + "".join(comments) + "".join(f"    {item},\n" for item in items)


def table_entry(array, bpm):
    return f"{{{array}, BPM({bpm})}}"


@dataclass
class Melody:
    enum: str
    array: str
    source: str  # the array it was loaded from, or None if it is new
    notes: list
    bpm: int


def parse_model(source, model):
    """Check the edited melodies sent by the editor: {group key: [melody]}."""
    errors = []
    groups = {}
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
            enum_name, array, origin, raw_notes, bpm = (
                item.get(k) for k in ("enum", "array", "source", "notes", "bpm")
            )
            for kind, name in (("enum name", enum_name), ("array name", array)):
                if not isinstance(name, str) or not IDENTIFIER.match(name):
                    errors.append(f"{where}: the {kind} {name!r} is not a valid C++ identifier")
            if not (isinstance(bpm, int) and not isinstance(bpm, bool) and MIN_BPM <= bpm <= MAX_BPM):
                errors.append(f"{where}: the tempo {bpm!r} must be a whole number of BPM from {MIN_BPM} to {MAX_BPM}")
            if origin is not None and origin not in source.notes:
                errors.append(f"{where}: unknown source array {origin!r}")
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
            name = enum_name if isinstance(enum_name, str) else where
            if not normalized:
                errors.append(f"{name}: a melody needs a length (at least one note or pause)")
            if len(normalized) > MAX_ENTRIES:
                errors.append(
                    f"{name}: {len(normalized)} notes and pauses is more than the buzzer can index ({MAX_ENTRIES})"
                )
            if isinstance(bpm, int) and MIN_BPM <= bpm <= MAX_BPM and normalized:
                longest = max(beats for _, beats in normalized)
                if longest * beat_ms(bpm) > MAX_ENTRY_MS:
                    errors.append(
                        f"{name}: a note or pause of {longest} beats is longer than the buzzer can wait for"
                        f" ({MAX_ENTRY_MS / 1000:.1f} s) at {bpm} BPM"
                    )
            melodies.append(Melody(enum_name, array, origin, notes, bpm))
        groups[group.key] = melodies
    if errors:
        raise ValidationError(errors)

    # Enum values and arrays share the global namespace
    all_melodies = [m for g in GROUPS for m in groups[g.key]]
    reserved = (
        CPP_KEYWORDS
        | OTHER_NAMES
        | set(source.tones)
        | {g.enum for g in GROUPS}
        | {g.table for g in GROUPS}
        | {e.count_name for e in source.enums.values()}
    )
    listed = {name for t in source.tables.values() for name in t.names}
    reserved |= set(source.arrays) - listed  # arrays that are not melodies of either list
    seen = {}
    for melody in all_melodies:
        for name in (melody.enum, melody.array):
            if name in reserved:
                errors.append(f"The name {name} is already used for something else in melody.h/melody.cpp")
            elif name in seen:
                errors.append(f"The name {name} is used more than once")
            seen[name] = True
    origins = [m.source for m in all_melodies if m.source is not None]
    for origin in sorted({o for o in origins if origins.count(o) > 1}):
        errors.append(f"More than one melody claims to come from {origin}")
    if errors:
        raise ValidationError(errors)
    return groups


def apply_edits(text, edits):
    """Apply (start, end, replacement) edits that do not overlap."""
    result = text
    limit = len(text) + 1
    for start, end, replacement in sorted(edits, key=lambda e: (e[0], e[1]), reverse=True):
        if end > limit:
            raise AssertionError("Overlapping edits")
        result = result[:start] + replacement + result[end:]
        limit = start
    return result


def anchor_before_tables(source):
    """Where to put new arrays when their group has none: above the tables and their comments."""
    start = min(find_table(source.cpp_text, g.table)[0] for g in GROUPS)
    lines = source.cpp_text[:start].split("\n")[:-1]
    while lines and lines[-1].strip().startswith("//"):
        lines.pop()
    return sum(len(line) + 1 for line in lines)


def apply(source, model):
    """Return the new (cpp_text, h_text) for the edited melodies.

    Raises ValidationError if the model cannot be written.
    """
    groups = parse_model(source, model)
    cpp_edits, h_edits = [], []
    claimed = {m.source: m for g in GROUPS for m in groups[g.key] if m.source is not None}
    array_order = list(source.arrays)  # file order

    for group in GROUPS:
        melodies = groups[group.key]
        originals = [name for name in array_order if name in source.tables[group.key].names]
        for name in originals:
            span = source.arrays[name]
            melody = claimed.get(name)
            if melody is None:
                cpp_edits.append((span.start, span.end + source.cpp_text.startswith("\n", span.end), ""))
            elif melody.array != name or normalize(melody.notes) != normalize(source.notes[name]):
                cpp_edits.append((span.start, span.end, generate_array(melody.array, melody.notes)))

        new = [m for m in melodies if m.source is None]
        if new:
            kept = [name for name in originals if name in claimed]
            if kept:
                anchor = source.arrays[kept[-1]].end
                code = "".join("\n" + generate_array(m.array, m.notes) for m in new)
            else:
                anchor = anchor_before_tables(source)
                code = "".join(generate_array(m.array, m.notes) + "\n" for m in new)
            cpp_edits.append((anchor, anchor, code))

        table = source.tables[group.key]
        entries = [(m.array, m.bpm) for m in melodies]
        if entries != list(zip(table.names, table.bpms)):
            old_body = source.cpp_text[table.body.start : table.body.end]
            items = [table_entry(array, bpm) for array, bpm in entries]
            cpp_edits.append((table.body.start, table.body.end, generate_list_body(old_body, items)))

        enum = source.enums[group.key]
        enum_names = [m.enum for m in melodies]
        if enum_names != enum.names:
            old_body = source.h_text[enum.body.start : enum.body.end]
            body = generate_list_body(old_body, enum_names + [enum.count_name])
            h_edits.append((enum.body.start, enum.body.end, body))

    return apply_edits(source.cpp_text, cpp_edits), apply_edits(source.h_text, h_edits)


def diff(source, cpp_text, h_text):
    chunks = []
    for path, old, new in ((CPP_PATH, source.cpp_text, cpp_text), (H_PATH, source.h_text, h_text)):
        if old != new:
            chunks += difflib.unified_diff(
                old.splitlines(keepends=True),
                new.splitlines(keepends=True),
                fromfile=f"a/{path.as_posix()}",
                tofile=f"b/{path.as_posix()}",
            )
    return "".join(chunks)


def write(source, cpp_text, h_text):
    """Write the files that changed; return their paths."""
    written = []
    for path, old, new, crlf in (
        (CPP_PATH, source.cpp_text, cpp_text, source.cpp_crlf),
        (H_PATH, source.h_text, h_text, source.h_crlf),
    ):
        if old != new:
            (source.root / path).write_bytes((new.replace("\n", "\r\n") if crlf else new).encode())
            written.append(path.as_posix())
    return written
