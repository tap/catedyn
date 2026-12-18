#!/usr/bin/env python3
# Copyright 2026 Timothy Place
"""The carry: catedyn's copy of the dynamics, made from catenae at the pin.

    scripts/carry.py [--catenae DIR]              write the carried files into this tree
    scripts/carry.py [--catenae DIR] --check      say whether the tree holds what it would write
    scripts/carry.py [--catenae DIR] --list       print each carried file's path, one a line
    scripts/carry.py --discover --include DIR...  find scripts/carry_names.txt again, by compiling

Until the stages leave catenae, catenae's copy is the source and catedyn's is this script's output
from catenae at the commit `catenae.pin` names, made again when the pin moves and never edited by
hand (catenae's docs/design/breakout.md, E20): a fix is made in catenae. The checkout is found as
the build finds it, `CATEDYN_CATENAE_ROOT` or `../catenae`, and must be at the pin unless
`--any-commit` says otherwise.

What is carried, and by what rules:

  the library   catenae's seven headers of the dynamics, their kernel and their designer, into
                include/catedyn/ and src/: in CATEDYN_BEGIN_NAMESPACE, each name of catenae's that
                they use unqualified written catenae::NAME (carry_names.txt), each specialisation
                of a trait of catenae's moved into namespace catenae after catedyn's closes, each
                message "catedyn: ...".
  the batteries the dynamics' test files and their support header, into tests/: each
                catenae::NAME of a name the library declares written catedyn::NAME.
  the cases     the compile-fail cases that name the dynamics, into tests/compile_fail/: as the
                batteries, catenae's fixtures read as catedyn's, and an expected message of the
                library's read as catedyn's.
  the tables    the examples' headers the batteries include, into examples/.
  the programs  the examples' programs of the dynamics, and the host's helper and the loudness
                example's meters and K-weighting they include, into examples/: as the batteries.
  the C ABI     the dynamics' sections of catenae's C ABI and the loudness section, whose meters
                the leveling notebook reads, into capi/: each definitions file as a
                battery, its definitions made under the prefix catedyn_c_ and its section
                CATEDYN_C_<NOTEBOOK>; their sections of catenae's manifest, with a macro of every
                one, written as catedyn_manifest.h; and the shared target's exports, each row's
                functions under the prefix, written as exports.txt.
  the workloads the ratchet's three of the dynamics, into bench/icount/: as the batteries, each
                binary named catedyn_icount_ where catenae's is catenae_icount_.
  the documents the dynamics' requirement documents and their grammar, into requirements/.

Everywhere: an include of a carried header names catedyn's, a header's guard is the one its new
path asks for, and a requirement of the dynamics is CDY- where it was CAT-, its number kept (E28);
a requirement of catenae's that stays keeps its CAT-. NOTICE.md's list of carried files, between
its two markers, is this script's too.
"""
import argparse
import difflib
import os
import pathlib
import re
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent
NAMES = HERE / "carry_names.txt"
PIN = ROOT / "catenae.pin"
NOTICE = ROOT / "NOTICE.md"
NOTICE_BEGIN = "<!-- carried: begin, written by scripts/carry.py -->"
NOTICE_END = "<!-- carried: end -->"

LIBRARY_HEADERS = ["agc", "agc_design", "compressor", "limiter", "expander", "dynamics_design", "detect"]
LIBRARY = {f"include/catenae/{n}.h": f"include/catedyn/{n}.h" for n in LIBRARY_HEADERS}
LIBRARY["include/catenae/detail/dynamics_kernel.h"] = "include/catedyn/detail/dynamics_kernel.h"
LIBRARY["src/dynamics_design.cpp"] = "src/dynamics_design.cpp"

BATTERIES = {f"tests/{n}": f"tests/{n}" for n in [
    "test_agc.cpp", "test_agc_design.cpp", "test_agc_fixed.cpp", "test_detect.cpp", "test_dynamics.cpp",
    "test_dynamics_design.cpp", "test_dynamics_fixed.cpp", "test_keyed_dynamics.cpp", "detect_support.h"]}

# Each compile-fail case that names the dynamics: those named for them, and the refusals of a
# weighting's or a detector's filter that takes a control, a key or a backing.
CASE_NAMED = re.compile(r"^(agc|compressor|limiter|expander|detect|dynamics)_.*\.cpp$")
CASE_HELD = re.compile(r"^(control|key|backing)_in_(agc_weighting|detect_filter)\.cpp$")

TABLES = {f"examples/{n}": f"examples/{n}" for n in
          ["dynamics_tables.h", "leveling_tables.h", "leveling.h", "ducking.h"]}

PROGRAMS = {f"examples/{n}": f"examples/{n}" for n in
            ["dynamics.cpp", "leveling.cpp", "ducking.cpp", "flush_to_zero.h", "loudness.h"]}

# The C ABI's sections of the dynamics: a notebook's definitions file, and its section of the manifest.
# The loudness section is an instrument: the leveling notebook reads a programme's loudness with its meters.
SECTIONS = ["dynamics", "leveling", "ducking", "loudness"]
CAPI = {f"capi/{n}.cpp": f"capi/{n}.cpp" for n in SECTIONS}
MANIFEST = "capi/catedyn_manifest.h"
EXPORTS = "capi/exports.txt"
# Each kind of row's functions, after its name; a maker's, a setter's and a reader's are named by the row.
ROW_FUNCTIONS = {
    "X": ["configuration_copy", "init", "layout", "outputs_for", "process"],
    "K": ["configuration_copy", "init", "layout", "outputs_for", "process"],
    "Y": ["configuration_copy", "init", "layout", "outputs_for", "process"],
    "B": ["backing_sizes", "configuration_copy", "init", "layout", "outputs_for", "process"],
    "BK": ["backing_sizes", "configuration_copy", "init", "layout", "outputs_for", "process"],
    "J": ["configuration_copy", "init", "layout", "pull", "push", "report"]}
LIBRARY_FUNCTIONS = ["build", "entries", "functions", "manifest", "set_flush_to_zero"]

# The ratchet's workloads of the dynamics, counted beside catenae's (bench/CMakeLists.txt).
BENCH = {f"bench/icount/{n}_main.cpp": f"bench/icount/{n}_main.cpp" for n in ["agc", "dynamics", "dynamics_design"]}

DOCUMENTS = {f"requirements/{n}.sdoc": f"requirements/{n}.sdoc" for n in
             ["agc", "compressor", "limiter", "expander", "dynamics_design", "detect"]}
DOCUMENTS["requirements/catenae.sgra"] = "requirements/catenae.sgra"

# The areas of the dynamics' requirements, the longer first where one begins another.
AREAS = ["AGC-DESIGN", "AGC", "COMPRESSOR", "LIMITER", "EXPANDER", "DYNAMICS-DESIGN", "DETECT"]
REQUIREMENT = re.compile(r"\bCAT-((?:%s)-\d{3})\b" % "|".join(AREAS))

TOKEN = re.compile(r'''
    (?P<line_comment>//[^\n]*)
  | (?P<block_comment>/\*.*?\*/)
  | (?P<string>"(?:\\.|[^"\\\n])*")
  | (?P<char>'(?:\\.|[^'\\\n])')
  | (?P<directive>^[ \t]*\#[^\n]*)
  | (?P<ident>[A-Za-z_][A-Za-z_0-9]*)
  | (?P<other>.)
''', re.S | re.M | re.X)
IDENT = re.compile(r"[A-Za-z_][A-Za-z_0-9]*")
# The words after which an identifier is not one being declared.
NOT_A_TYPE = {"return", "constexpr", "static", "const", "typename", "using", "struct", "class", "public", "private",
              "protected", "else", "case", "template", "inline", "explicit", "friend", "noexcept", "volatile", "new",
              "sizeof", "decltype", "operator", "throw", "goto", "mutable", "virtual", "extern", "do",
              "CATENAE_ALWAYS_INLINE", "CATENAE_NOINLINE", "CATENAE_CONSTINIT"}
# `made` is catenae's helper only where it takes template arguments; elsewhere a local of that name.
ONLY_AS_TEMPLATE = {"made"}
TRAIT = re.compile(r"^struct (is_stage|holds_view|is_chain)<")
GUARD = re.compile(r"^#ifndef (CATENAE_[A-Z0-9_]+_H)\s*$", re.M)


def carried_include(text: str) -> str:
    """An include of a carried header names catedyn's; catenae's namespace header, catedyn's."""
    stems = "|".join(LIBRARY_HEADERS)
    text = re.sub(r'"catenae/((?:%s)\.h|detail/dynamics_kernel\.h)"' % stems, r'"catedyn/\1"', text)
    text = text.replace('"catenae/namespace.h"', '"catedyn/namespace.h"')
    return text.replace('"catenae_fixtures/', '"catedyn_fixtures/')


def guard(text: str, to: str) -> str:
    """The guard the file's new path asks for, as catenae's check_guards.py derives it."""
    m = GUARD.search(text)
    if not m:
        return text
    path = to[len("include/catedyn/"):] if to.startswith("include/catedyn/") else to
    return re.sub(r"\b%s\b" % m.group(1), "CATEDYN_" + re.sub(r"[^A-Za-z0-9]", "_", path).upper(), text)


def requirements(text: str) -> str:
    return REQUIREMENT.sub(r"CDY-\1", text)


def qualify(text: str, names: set[str]) -> str:
    """Each name of catenae's that stands unqualified, written catenae::NAME."""
    out, last, before = [], "", ""  # last: the code before this token, less spaces; before: the token before
    for m in TOKEN.finditer(text):
        kind, tok = m.lastgroup, m.group()
        declared = bool(IDENT.fullmatch(before)) and before not in NOT_A_TYPE  # `float check`: a declaration
        local = tok in ONLY_AS_TEMPLATE and text[m.end():m.end() + 1] != "<"
        if kind == "ident" and tok in names and not last.endswith(("::", ".", "->")) and not declared and not local:
            out.append(f"catenae::{tok}")
        else:
            out.append(tok)
        if kind in ("ident", "other", "string", "char") and not tok.isspace():
            last = (last + tok)[-4:]
            before = tok
    return "".join(out)


def requalify(text: str, names: set[str]) -> str:
    """catenae::NAME, for a NAME the library declares, written catedyn::NAME, comments too."""
    if not names:
        return text
    alternatives = "|".join(sorted(map(re.escape, names), key=len, reverse=True))
    pattern = re.compile(r"\bcatenae::(?:detail::)?(%s)\b" % alternatives)
    return pattern.sub(lambda m: m.group().replace("catenae::", "catedyn::", 1), text)


def library(text: str, to: str, names: dict[str, set[str]]) -> str:
    text = guard(carried_include(text), to)
    text = text.replace('"catenae: ', '"catedyn: ')
    # The traits are catenae's: specialised in its namespace, after catedyn's closes.
    body, traits = [], []
    for line in text.splitlines(keepends=True):
        if TRAIT.match(line):
            template = [body.pop()]
            while body and body[-1].lstrip().startswith("///"):
                template.insert(0, body.pop())
            while body and body[-1].strip() == "":
                body.pop()
            traits.append(("".join(template), line))
        else:
            body.append(line)
    text = qualify("".join(body), names["catenae"])
    text = text.replace("CATENAE_BEGIN_NAMESPACE", "CATEDYN_BEGIN_NAMESPACE")
    end = "CATEDYN_END_NAMESPACE\n"
    if traits:
        own = "|".join(sorted(names["catedyn"], key=len, reverse=True))
        specialisations = []
        for template, line in traits:
            line = re.sub(r"(?<![:\w])(%s)<" % own, r"catedyn::\1<", line)
            line = re.sub(r"(?<![:\w])detail::", "catedyn::detail::", line)
            specialisations.append(template + line)
        end += "\n\nnamespace catenae {\n\n" + "\n\n".join(specialisations) + "\n} // namespace catenae\n"
    text = re.sub(r"\n*CATENAE_END_NAMESPACE\n", "\n\n\n" + end, text)
    if '"catedyn/namespace.h"' not in text:
        text = text.replace("\nCATEDYN_BEGIN_NAMESPACE", '\n#include "catedyn/namespace.h"\n\nCATEDYN_BEGIN_NAMESPACE', 1)
    return requirements(text)


def user(text: str, to: str, names: dict[str, set[str]]) -> str:
    """A battery, a case or a table: catedyn's headers, and catedyn's names where they were catenae's."""
    text = guard(carried_include(text), to)
    text = requalify(text, names["catedyn"]).replace("catenae_fixtures::", "catedyn_fixtures::")
    return requirements(text)


def workload(text: str, to: str, names: dict[str, set[str]]) -> str:
    """A workload of the ratchet: as a battery, its binary catedyn_icount_ where it was catenae_icount_."""
    return user(text, to, names).replace("catenae_icount_", "catedyn_icount_")


def case(text: str, to: str, names: dict[str, set[str]], messages: set[str]) -> str:
    """A compile-fail case: its expected message is catedyn's where the library now says it."""
    text = user(text, to, names)

    def expect(m: re.Match) -> str:
        said = m.group(2)
        return m.group(1) + ("catedyn: " + said if any(said in message for message in messages) else "catenae: " + said)

    return re.sub(r"^(// Expect: .*?)catenae: (.*)$", expect, text, flags=re.M)


def document(text: str) -> str:
    text = re.sub(r"\binclude/catenae/(%s)\.h\b" % "|".join(LIBRARY_HEADERS), r"include/catedyn/\1.h", text)
    return requirements(text)


def formatted(text: str, to: str) -> str:
    """C++ as clang-format writes it under catedyn's .clang-format, catenae's own, the version CI pins."""
    if not to.endswith((".h", ".cpp")):
        return text
    tool = os.environ.get("CLANG_FORMAT") or ("clang-format-18" if shutil.which("clang-format-18") else "clang-format")
    run = subprocess.run([tool, f"--style=file:{ROOT / '.clang-format'}", f"--assume-filename={ROOT / to}"],
                         input=text, text=True, capture_output=True, check=True)
    return run.stdout


def read_names() -> dict[str, set[str]]:
    names: dict[str, set[str]] = {"catenae": set(), "catedyn": set()}
    for line in NAMES.read_text().splitlines():
        if line.strip() and not line.startswith("#"):
            where, name = line.split()
            names[where].add(name)
    return names


def cases(catenae: pathlib.Path) -> dict[str, str]:
    folder = catenae / "tests/compile_fail"
    return {f"tests/compile_fail/{p.name}": f"tests/compile_fail/{p.name}" for p in sorted(folder.glob("*.cpp"))
            if CASE_NAMED.match(p.name) or CASE_HELD.match(p.name)}


def carried(catenae: pathlib.Path) -> list[str]:
    """Every carried file's path in catedyn, NOTICE.md aside."""
    return sorted([*LIBRARY.values(), *BATTERIES.values(), *TABLES.values(), *PROGRAMS.values(), *CAPI.values(),
                   MANIFEST, EXPORTS, *BENCH.values(), *cases(catenae).values(), *DOCUMENTS.values()])


def carry(catenae: pathlib.Path, pin: str) -> dict[str, str]:
    """Every carried file's path in catedyn and its text."""
    names, out = read_names(), {}
    for rel, to in LIBRARY.items():
        out[to] = library((catenae / rel).read_text(), to, names)
    messages = {m.group(1) for text in out.values() for m in re.finditer(r'"catedyn: ((?:\\.|[^"\\])*)"', text)}
    for rel, to in {**BATTERIES, **TABLES, **PROGRAMS}.items():
        out[to] = user((catenae / rel).read_text(), to, names)
    for rel, to in CAPI.items():
        out[to] = capi_section((catenae / rel).read_text(), to, names)
    manifest = (catenae / "capi/catenae_manifest.h").read_text()
    out[MANIFEST] = manifest_header(manifest)
    out[EXPORTS] = exports(manifest)
    for rel, to in BENCH.items():
        out[to] = workload((catenae / rel).read_text(), to, names)
    for rel, to in cases(catenae).items():
        out[to] = case((catenae / rel).read_text(), to, names, messages)
    for rel, to in DOCUMENTS.items():
        out[to] = document((catenae / rel).read_text())
    out = {to: formatted(text, to) for to, text in out.items()}
    out["NOTICE.md"] = notice(catenae, pin, sorted(out))
    return out


def capi_section(text: str, to: str, names: dict[str, set[str]]) -> str:
    """A definitions file: as a battery, its definitions under catedyn's prefix and its section catedyn's."""
    text = user(text, to, names)
    text = text.replace('#include "catenae_c_definitions.h"\n', '#include "catedyn_c.h"\n', 1)
    lines = text.split("\n")
    last = max(i for i, line in enumerate(lines) if line.startswith("#include "))
    lines[last + 1:last + 1] = ["", "#define CATENAE_C_PREFIX catedyn_c_", '#include "catenae_c_definitions.h"']
    text = "\n".join(lines)
    return re.sub(r"CATENAE_C_DEFINE_SECTION\(CATENAE_C_(\w+)\)", r"CATENAE_C_DEFINE_SECTION(CATEDYN_C_\1)", text)


def sections(manifest: str) -> list[str]:
    """Each dynamics section of catenae's manifest, its comment above it, its macro catedyn's."""
    out = []
    for name in SECTIONS:
        macro = f"CATENAE_C_{name.upper()}"
        m = re.search(r"(/\* notebooks/%s\.ipynb.*?\*/\n#define %s\(.*?[^\\]\n)" % (name, macro), manifest, re.S)
        if not m:
            raise SystemExit(f"carry: no section {macro} in catenae's capi/catenae_manifest.h")
        out.append(m.group(1).replace(f"#define {macro}(", f"#define CATEDYN_C_{name.upper()}("))
    return out


def manifest_header(manifest: str) -> str:
    kinds = "X, J, M, D, P, R, K, Y, B, BK"
    every = "".join(f"    CATEDYN_C_{n.upper()}({kinds}) \\\n" for n in SECTIONS).rstrip(" \\\n") + "\n"
    return ("/* @file catedyn_manifest.h\n"
            " * @brief catedyn's C ABI manifest: the dynamics' sections of catenae's, each a notebook's,\n"
            " * CATEDYN_C_<NOTEBOOK>(X, J, M, D, P, R, K, Y, B, BK). catenae's capi/catenae_manifest.h says\n"
            " * what each kind of row and each column is. The loudness section is the leveling notebook's\n"
            " * instrument, the programme's meters.\n"
            " *\n"
            " * Copyright 2026 Timothy Place\n"
            " */\n"
            "#ifndef CATEDYN_CAPI_CATEDYN_MANIFEST_H\n"
            "#define CATEDYN_CAPI_CATEDYN_MANIFEST_H\n\n"
            "/* clang-format off */\n\n"
            + "\n".join(sections(manifest)) +
            "\n/* Every section. */\n"
            f"#define CATEDYN_C_MANIFEST({kinds}) \\\n" + every +
            "\n/* clang-format on */\n\n"
            "#endif // CATEDYN_CAPI_CATEDYN_MANIFEST_H\n")


def exports(manifest: str) -> str:
    """The shared target's exports: each row's functions and the library's own, under catedyn's prefix."""
    names = [f"catedyn_c_{f}" for f in LIBRARY_FUNCTIONS]
    for section in sections(manifest):
        for kind, row in re.findall(r"^\s*(BK|[XJMDPRKYB])\((.*?)(?:\)\s*\\?)?$", section, re.M):
            fields = [f.strip() for f in row.split(",")]
            if kind in ROW_FUNCTIONS:
                names += [f"catedyn_c_{fields[0]}_{f}" for f in ROW_FUNCTIONS[kind]]
            elif kind == "M":
                names.append(f"catedyn_c_{fields[0]}_{fields[1]}")
            elif kind == "D":
                names += [f"catedyn_c_{fields[0]}_{fields[1]}", f"catedyn_c_{fields[0]}_{fields[1]}_layout"]
            elif kind == "P":
                names.append(f"catedyn_c_{fields[0]}_set_{fields[1]}")
            elif kind == "R":
                names.append(f"catedyn_c_{fields[0]}_{fields[1]}")
    head = ("# Copyright 2026 Timothy Place\n#\n"
            "# The shared target's exports, one a line in byte order: the C ABI's functions and no others,\n"
            "# each row's of capi/catedyn_manifest.h and the library's five. Written by scripts/carry.py;\n"
            "# capi.TheSharedTargetExportsTheManifest compares the library's dynamic symbols with it.\n")
    return head + "".join(f"{n}\n" for n in sorted(set(names)))


def notice(catenae: pathlib.Path, pin: str, carried: list[str]) -> str:
    """NOTICE.md with its list of carried files, between its markers, made again."""
    text = NOTICE.read_text()
    begin, end = text.index(NOTICE_BEGIN), text.index(NOTICE_END)
    sources = {to: rel for rel, to in {**LIBRARY, **BATTERIES, **TABLES, **PROGRAMS, **CAPI, **BENCH, **DOCUMENTS,
                                       **cases(catenae)}.items()}
    sources[MANIFEST] = "capi/catenae_manifest.h"
    sources[EXPORTS] = "capi/catenae_manifest.h"
    rows = [f"| `{to}` | `{sources[to]}` |" for to in carried]
    listed = "\n".join([NOTICE_BEGIN, "",
                        f"Carried from catenae at `{pin}` by `scripts/carry.py`, {len(rows)} files:", "",
                        "| In catedyn | From catenae |", "|---|---|", *rows, ""])
    return text[:begin] + listed + text[end:]


def checkout() -> pathlib.Path:
    return pathlib.Path(os.environ.get("CATEDYN_CATENAE_ROOT") or ROOT.parent / "catenae").resolve()


def head(catenae: pathlib.Path) -> str:
    return subprocess.run(["git", "-C", str(catenae), "rev-parse", "HEAD"], check=True, capture_output=True,
                          text=True).stdout.strip()


def discover(includes: list[str]) -> int:
    """carry_names.txt found again: what `using` compiles for, over the carried headers."""
    compiler = os.environ.get("CXX", "c++")
    flags = ["-x", "c++", "-std=c++17", "-fsyntax-only", f"-I{ROOT / 'include'}", *[f"-I{d}" for d in includes]]

    def compiles(source: str) -> bool:
        return subprocess.run([compiler, *flags, "-"], input=source, text=True, capture_output=True).returncode == 0

    catenae = checkout()
    ids = set()
    for rel in LIBRARY:
        ids |= {m.group() for m in TOKEN.finditer((catenae / rel).read_text()) if m.lastgroup == "ident"}
    head_of_catenae = "".join(f'#include "catenae/{h}.h"\n' for h in ["stage", "convert", "expected", "log_domain"])
    found = [f"catenae {n}" for n in sorted(ids - {"fixed", "key", "stage"})
             if compiles(head_of_catenae + f"using catenae::{n};\n")]
    users = "".join((catenae / rel).read_text() for rel in {**BATTERIES, **TABLES, **PROGRAMS, **CAPI, **cases(catenae)})
    head_of_catedyn = "".join(f'#include "catedyn/{h}.h"\n' for h in ["agc", "compressor", "expander", "limiter"])
    for n in sorted(set(re.findall(r"\bcatenae::(?:detail::)?([A-Za-z_]\w*)", users))):
        if any(compiles(head_of_catedyn + f"using {q};\n") for q in (f"catedyn::{n}", f"catedyn::detail::{n}")):
            found.append(f"catedyn {n}")
    found.append("catedyn detect")  # a namespace, which a using-declaration does not name
    text = NAMES.read_text()
    preamble = "".join(line + "\n" for line in text.splitlines() if line.startswith("#"))
    written = preamble + "".join(f"{n}\n" for n in sorted(set(found)))
    if written == text:
        print(f"carry_names.txt: as committed ({len(set(found))} names)")
        return 0
    NAMES.write_text(written)
    print("carry_names.txt: written again; see git diff")
    return 1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--catenae", type=pathlib.Path, help="the catenae checkout (default: as the build finds it)")
    ap.add_argument("--check", action="store_true", help="write nothing; fail where the tree differs")
    ap.add_argument("--list", action="store_true", help="print each carried file's path, one a line")
    ap.add_argument("--any-commit", action="store_true", help="carry from the checkout wherever it stands")
    ap.add_argument("--discover", action="store_true", help="find carry_names.txt again by compiling")
    ap.add_argument("--include", action="append", default=[], help="with --discover: catenae's include paths")
    args = ap.parse_args()
    if args.discover:
        return discover(args.include)
    catenae = (args.catenae or checkout()).resolve()
    pin = PIN.read_text().split()[0]
    at = head(catenae)
    if at != pin and not args.any_commit:
        print(f"carry: {catenae} is at {at[:12]}, not at the pin {pin[:12]} (catenae.pin); "
              "check it out there, or pass --any-commit", file=sys.stderr)
        return 2
    if args.list:
        print("\n".join(carried(catenae)))
        return 0
    out = carry(catenae, pin)
    differ = []
    for to, text in sorted(out.items()):
        path = ROOT / to
        if args.check:
            if not path.exists() or path.read_text() != text:
                differ.append(to)
                old = path.read_text().splitlines(keepends=True) if path.exists() else []
                sys.stdout.writelines(list(difflib.unified_diff(old, text.splitlines(keepends=True), to, to))[:40])
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text)
    if args.check:
        if differ:
            print(f"carry: {len(differ)} file(s) are not what scripts/carry.py writes from catenae at {pin[:12]}: "
                  + ", ".join(differ), file=sys.stderr)
            return 1
        print(f"carry: {len(out) - 1} carried files, each the script's output from catenae at {pin[:12]}")
        return 0
    print(f"carry: wrote {len(out) - 1} carried files from catenae at {at[:12]}, and NOTICE.md's list")
    return 0


if __name__ == "__main__":
    sys.exit(main())
