#!/usr/bin/env python3
"""Refuse raw control bytes in source files.

A tool that strips one level of backslashes (a bash heredoc, python -c "...") turns an
intended escape into a raw byte: \\brief lands as 0x08 + "rief", \\0 as a NUL. This check
fails a push whose commits write a *.c *.cpp *.h *.hpp *.cs *.py *.md file holding any byte
below 0x20 other than TAB, LF and CR. A file that starts with the UTF-16LE BOM (FF FE) is
skipped: its NULs are the encoding.

    control_bytes.py range                 print the git revisions a push brought in (env:
                                           BEFORE, GITHUB_SHA, GITHUB_REF), for `check`
    control_bytes.py check <revs...>       the newest version of each source file those
                                           commits write
    control_bytes.py check --tree [<rev>]  every source file in one commit (default HEAD)

Prints one line per problem (a GitHub annotation when run under Actions) and exits 1 if it
found any. Each file is checked whole, since a corrupted file is broken wherever the byte
sits; a file the push does not write is not blamed on it. A commit on top that puts the
escape back clears the failure. Python 3.8+, nothing but git.

The same file, with its tests and workflow, is kept unchanged in several repositories: change
every copy together.
"""

from __future__ import annotations

import os
import re
import subprocess
import sys
from typing import Dict, List, Optional, Sequence, Tuple

MAIN = "origin/main"
MAIN_REF = "refs/heads/main"
ZERO_SHA = "0" * 40

EXTENSIONS = (".c", ".cpp", ".h", ".hpp", ".cs", ".py", ".md")
CONTROL_BYTE = re.compile(rb"[\x00-\x08\x0b\x0c\x0e-\x1f]")
# UTF-16LE (an MFC resource.h, say) is full of 0x00 bytes by design: known by its BOM.
UTF16LE_BOM = b"\xff\xfe"
# The escape that most likely produced each byte, for the message.
ESCAPES = {0x00: "\\0", 0x07: "\\a", 0x08: "\\b", 0x0B: "\\v", 0x0C: "\\f", 0x1B: "\\e"}
# Lines reported per file; the rest are counted.
MAX_LINES_PER_FILE = 10


def annotation_data(text: str) -> str:
    """Text escaped for the message of a GitHub workflow command."""
    return text.replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A")


def annotation_property(text: str) -> str:
    """Text escaped for a property (file=...) of a GitHub workflow command."""
    return annotation_data(text).replace(":", "%3A").replace(",", "%2C")


class Report:
    """Collects problems; prints each as a GitHub annotation under Actions, else as text."""

    def __init__(self) -> None:
        self.errors = 0
        self.annotate = os.environ.get("GITHUB_ACTIONS") == "true"

    def error(self, message: str, path: Optional[str] = None, line: Optional[int] = None) -> None:
        self.errors += 1
        location = f"{path}:{line}: " if path and line else (f"{path}: " if path else "")
        if self.annotate:
            # The location goes in the text too: the job log keeps only the text, and GitHub
            # shows at most 10 annotations per step.
            where = ""
            if path:
                where = f" file={annotation_property(path)}" + (f",line={line}" if line else "")
            print(f"::error{where}::{annotation_data(location + message)}")
        else:
            print(f"{location}error: {message}")


def git(*args: str, stdin: Optional[bytes] = None) -> bytes:
    """Runs git and returns its stdout; a git failure ends the check with git's message."""
    result = subprocess.run(["git", *args], input=stdin, capture_output=True)
    if result.returncode != 0:
        sys.stderr.write(result.stderr.decode("utf-8", "replace"))
        raise SystemExit(f"control_bytes: git {' '.join(args[:3])} ... failed ({result.returncode})")
    return result.stdout


def commit_exists(sha: str) -> bool:
    return subprocess.run(["git", "cat-file", "-e", f"{sha}^{{commit}}"],
                          capture_output=True).returncode == 0


# --- range -----------------------------------------------------------------------------------

def push_revisions(before: str, sha: str, ref: str, base: str = MAIN) -> List[str]:
    """The revisions a push or pull request brought in, as git rev-list arguments.

    An ordinary push is before..sha. A new branch, a force-push or a manual run has no usable
    `before`: a branch then checks what it has that main lacks; main checks its tip commit.
    On any branch but main, commits already on `base` (main, or a pull request's base branch)
    are excluded, so a push is never blamed for someone else's code. A pull request is given
    no `before` (the workflow passes one only for a push), so every run checks all that the
    pull request's merge commit adds to its base, not just the commits pushed last.
    """
    if before and before != ZERO_SHA and commit_exists(before):
        revisions = [f"{before}..{sha}"]
    elif ref == MAIN_REF:
        revisions = [f"{sha}^!"] if commit_exists(f"{sha}^") else [sha]
    else:
        revisions = [sha, f"^{base}"]
    if ref != MAIN_REF and f"^{base}" not in revisions:
        revisions.append(f"^{base}")
    return revisions


def command_range(_: Sequence[str]) -> int:
    base_ref = os.environ.get("BASE_REF", "")          # a pull request's base branch
    revisions = push_revisions(os.environ.get("BEFORE", ""), os.environ["GITHUB_SHA"],
                               os.environ.get("GITHUB_REF", ""),
                               f"origin/{base_ref}" if base_ref else MAIN)
    count = git("rev-list", "--count", *revisions).decode().strip()   # proves they resolve
    sys.stderr.write(f"control_bytes: {' '.join(revisions)} = {count} commits\n")
    print(" ".join(revisions))
    return 0


# --- the files to check ----------------------------------------------------------------------

def written_files(revisions: Sequence[str]) -> List[Tuple[str, str]]:
    """(path, blob id) of the newest version of each file the commits in the revisions write.

    Newest first (--topo-order: no commit before its children), so a later commit that puts
    the escape back, or deletes the file, supersedes what an earlier one wrote: a push is
    judged by what it leaves, and a fix on top clears a failure without rewriting history.
    A merge counts only files that differ from every parent (a combined diff): what it takes
    unchanged from one side, e.g. from main, is not its own. Renames are not followed, so a
    moved file is checked at its new path."""
    raw = git("log", "--raw", "-z", "--no-abbrev", "--no-renames", "--diff-merges=combined",
              "--topo-order", "--format=", *revisions)
    newest: Dict[str, Optional[str]] = {}
    tokens = raw.split(b"\0")
    index = 0
    while index < len(tokens) - 1:
        meta = tokens[index].lstrip(b"\n")
        if not meta.startswith(b":"):
            index += 1
            continue
        # ":<modes...> <ids...> <status>", one mode and id per parent, then the result's.
        fields = meta.lstrip(b":").split()
        parents = len(meta) - len(meta.lstrip(b":"))
        modes, ids = fields[:parents + 1], fields[parents + 1:2 * parents + 2]
        path = tokens[index + 1].decode("utf-8", "replace")
        index += 2
        if path in newest:
            continue                    # a newer commit already wrote it
        # None: deleted, or no longer a regular file (a symlink, a submodule)
        regular = ids and modes[-1] in (b"100644", b"100755") and ids[-1].strip(b"0")
        newest[path] = ids[-1].decode() if regular else None
    return [(path, blob) for path, blob in newest.items() if blob]


def tree_files(revision: str) -> List[Tuple[str, str]]:
    """(path, blob id) for every regular file in one commit's tree."""
    out = git("ls-tree", "-r", "-z", "--full-tree", revision)
    files = []
    for entry in out.split(b"\0"):
        if not entry:
            continue
        meta, path = entry.split(b"\t", 1)
        mode, kind, blob = meta.decode().split()
        if kind == "blob" and mode in ("100644", "100755"):
            files.append((path.decode("utf-8", "replace"), blob))
    return files


def blob_contents(blobs: Sequence[str]) -> Dict[str, bytes]:
    """blob id -> content, read through one git cat-file --batch."""
    unique = list(dict.fromkeys(blobs))
    if not unique:
        return {}
    out = git("cat-file", "--batch", stdin="\n".join(unique).encode() + b"\n")
    contents: Dict[str, bytes] = {}
    position = 0
    while position < len(out):
        header_end = out.index(b"\n", position)
        header = out[position:header_end].decode().split()
        if len(header) != 3:            # "<sha> missing": a damaged or shallow clone
            raise SystemExit(f"control_bytes: git cat-file: {' '.join(header)}")
        sha, _kind, size = header
        start = header_end + 1
        contents[sha] = out[start:start + int(size)]
        position = start + int(size) + 1        # the content is followed by one LF
    return contents


# --- the check -------------------------------------------------------------------------------

def is_checked(path: str) -> bool:
    return path.lower().endswith(EXTENSIONS)


def control_byte_lines(content: bytes) -> List[Tuple[int, List[int]]]:
    """(line number, the control bytes on it) for each line holding one; nothing for UTF-16LE.

    Lines are counted by LF, as git and the annotations count them."""
    if content.startswith(UTF16LE_BOM):
        return []
    lines: Dict[int, List[int]] = {}
    line, scanned = 1, 0
    for match in CONTROL_BYTE.finditer(content):
        line += content.count(b"\n", scanned, match.start())
        scanned = match.start()
        found = lines.setdefault(line, [])
        if match.group(0)[0] not in found:
            found.append(match.group(0)[0])
    return sorted(lines.items())


def describe_bytes(values: Sequence[int]) -> str:
    return ", ".join(f"0x{value:02X}" + (f" ({ESCAPES[value]} without its backslash?)"
                                         if value in ESCAPES else "")
                     for value in values)


def command_check(arguments: Sequence[str]) -> int:
    if arguments and arguments[0] == "--tree":
        if len(arguments) > 2:
            raise SystemExit("control_bytes check --tree: give at most one revision")
        files = tree_files(arguments[1] if len(arguments) > 1 else "HEAD")
    else:
        files = written_files(arguments)
    report = Report()
    checked = [(path, blob) for path, blob in files if is_checked(path)]
    contents = blob_contents([blob for _, blob in checked])
    for path, blob in sorted(checked):
        found = control_byte_lines(contents[blob])
        for number, values in found[:MAX_LINES_PER_FILE]:
            report.error(f"raw control byte {describe_bytes(values)}: a tool that strips "
                         "backslashes (bash heredoc, python -c) wrote this file. Put the escape "
                         "back.", path, number)
        if len(found) > MAX_LINES_PER_FILE:
            report.error(f"... and {len(found) - MAX_LINES_PER_FILE} more lines with raw "
                         "control bytes.", path)
    print(f"control_bytes: {len(checked)} source file versions checked, "
          f"{report.errors} error(s)")
    return 1 if report.errors else 0


COMMANDS = {"range": command_range, "check": command_check}


def main(argv: Sequence[str]) -> int:
    # Piped on Windows, stdout is the ANSI code page: a path it lacks would end the report.
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="backslashreplace")
    if len(argv) < 2 or argv[1] not in COMMANDS:
        sys.stderr.write(__doc__ or "")
        return 2
    if argv[1] != "range" and len(argv) < 3:
        raise SystemExit(f"control_bytes {argv[1]}: no revisions given")
    return COMMANDS[argv[1]](argv[2:])


if __name__ == "__main__":
    sys.exit(main(sys.argv))
