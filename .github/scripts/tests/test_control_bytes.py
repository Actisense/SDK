"""Tests for control_bytes.py. Each builds a throwaway git repository.

    python -m unittest discover -s .github/scripts/tests
"""

from __future__ import annotations

import io
import os
import pathlib
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from unittest import mock

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import control_bytes  # noqa: E402


class Repo(unittest.TestCase):
    """A temporary repository with a main branch mirrored to origin/main; cwd is inside it."""

    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = pathlib.Path(self.tmp.name)
        self.cwd = os.getcwd()
        os.chdir(self.root)
        self.addCleanup(os.chdir, self.cwd)
        # No system or user git config: CI has none, and a developer's (core.autocrlf,
        # commit signing, git-lfs filters) would change what is being tested.
        empty_config = self.root.parent / f"{self.root.name}.gitconfig"
        empty_config.write_text("")
        self.addCleanup(empty_config.unlink)
        env = mock.patch.dict(os.environ, {
            "GIT_AUTHOR_NAME": "t", "GIT_AUTHOR_EMAIL": "t@t", "GIT_COMMITTER_NAME": "t",
            "GIT_COMMITTER_EMAIL": "t@t", "GIT_CONFIG_NOSYSTEM": "1",
            "GIT_CONFIG_GLOBAL": str(empty_config), "GITHUB_ACTIONS": ""})
        env.start()
        self.addCleanup(env.stop)
        self.git("init", "-q", "-b", "main")
        self.git("config", "core.autocrlf", "false")
        self.write("Src/base.py", "x = 1\n")
        self.base = self.commit("base")
        self.publish_main()

    def git(self, *args: str) -> str:
        return subprocess.run(["git", *args], check=True, capture_output=True,
                              text=True).stdout.strip()

    def write(self, path: str, content) -> None:
        target = self.root / path
        target.parent.mkdir(parents=True, exist_ok=True)
        if isinstance(content, bytes):
            target.write_bytes(content)
        else:
            target.write_text(content, newline="\n")

    def commit(self, message: str) -> str:
        self.git("add", "-A")
        self.git("commit", "-q", "--allow-empty", "-m", message)
        return self.git("rev-parse", "HEAD")

    def publish_main(self) -> None:
        self.git("update-ref", "refs/remotes/origin/main", "main")

    def run_check(self, arguments):
        out = io.StringIO()
        with redirect_stdout(out):
            status = control_bytes.command_check(arguments)
        return status, out.getvalue()


class RangeTest(Repo):

    def test_an_ordinary_push_to_main_is_before_to_sha(self):
        sha = self.commit("next")
        self.assertEqual(control_bytes.push_revisions(self.base, sha, "refs/heads/main"),
                         [f"{self.base}..{sha}"])

    def test_a_branch_push_also_excludes_main(self):
        self.git("switch", "-q", "-c", "topic")
        sha = self.commit("next")
        self.assertEqual(control_bytes.push_revisions(self.base, sha, "refs/heads/topic"),
                         [f"{self.base}..{sha}", "^origin/main"])

    def test_a_new_branch_checks_what_main_lacks(self):
        self.git("switch", "-q", "-c", "topic")
        sha = self.commit("next")
        self.assertEqual(control_bytes.push_revisions(control_bytes.ZERO_SHA, sha, "refs/heads/topic"),
                         [sha, "^origin/main"])

    def test_a_pull_request_checks_what_its_merge_adds_to_main(self):
        self.git("switch", "-q", "-c", "topic")
        sha = self.commit("next")
        self.assertEqual(control_bytes.push_revisions("", sha, "refs/pull/7/merge"),
                         [sha, "^origin/main"])

    def test_a_pull_request_is_excluded_from_its_own_base_branch(self):
        sha = self.commit("next")
        self.assertEqual(
            control_bytes.push_revisions("", sha, "refs/pull/7/merge", "origin/develop"),
            [sha, "^origin/develop"])

    def test_the_workflow_passes_before_only_for_a_push(self):
        workflow = (pathlib.Path(control_bytes.__file__).resolve().parents[1] / "workflows"
                    / "control-bytes.yml").read_text()
        self.assertIn("BEFORE: ${{ github.event_name == 'push' && github.event.before || '' }}",
                      workflow)
        self.assertIn("BASE_REF: ${{ github.base_ref }}", workflow)

    def test_a_force_push_to_main_checks_its_tip_commit(self):
        sha = self.commit("next")
        self.assertEqual(control_bytes.push_revisions(control_bytes.ZERO_SHA, sha, "refs/heads/main"),
                         [f"{sha}^!"])

    def test_the_range_command_fails_on_revisions_git_cannot_resolve(self):
        with mock.patch.dict(os.environ, {"BEFORE": "", "GITHUB_SHA": "nosuchref",
                                          "GITHUB_REF": "refs/heads/topic"}):
            with self.assertRaises(SystemExit):
                with redirect_stdout(io.StringIO()):
                    control_bytes.command_range([])


class ControlByteLinesTest(unittest.TestCase):

    def test_each_line_is_reported_once_with_its_distinct_bytes(self):
        content = b"ok\n\x08rief \x08x \x07a\nok\r\n\x0cile\n"
        self.assertEqual(control_bytes.control_byte_lines(content), [(2, [0x08, 0x07]), (4, [0x0C])])

    def test_tab_cr_and_lf_are_allowed(self):
        self.assertEqual(control_bytes.control_byte_lines(b"\tx\r\n\ty\n"), [])

    def test_every_disallowed_byte_is_caught(self):
        for value in list(range(0x00, 0x09)) + [0x0B, 0x0C] + list(range(0x0E, 0x20)):
            self.assertEqual(control_bytes.control_byte_lines(b"a" + bytes([value])), [(1, [value])])

    def test_utf16le_is_skipped_by_its_bom(self):
        text = "#define IDD_MAIN 100\r\n"
        self.assertEqual(control_bytes.control_byte_lines(b"\xff\xfe" + text.encode("utf-16-le")), [])
        # only the FF FE BOM is allowed: without it, or big-endian, the NUL bytes are refused
        self.assertNotEqual(control_bytes.control_byte_lines(text.encode("utf-16-le")), [])
        self.assertNotEqual(control_bytes.control_byte_lines(b"\xfe\xff" + text.encode("utf-16-be")), [])

    def test_the_message_names_the_lost_escape(self):
        self.assertEqual(control_bytes.describe_bytes([0x00, 0x01]),
                         "0x00 (\\0 without its backslash?), 0x01")


class CheckTest(Repo):

    def range_for(self, sha: str, ref: str, before: str = "", base_ref: str = "") -> list:
        out = io.StringIO()
        env = {"GITHUB_SHA": sha, "GITHUB_REF": ref, "BEFORE": before, "BASE_REF": base_ref}
        with mock.patch.dict(os.environ, env), redirect_stdout(out), \
                mock.patch("sys.stderr", io.StringIO()):
            control_bytes.command_range([])
        return out.getvalue().split()

    def pull_request_merge(self, into: str) -> str:
        """Merge topic into `into` the way GitHub builds refs/pull/N/merge."""
        self.git("switch", "-q", "--detach", into)
        self.git("merge", "-q", "--no-ff", "-m", "pr merge", "topic")
        return self.git("rev-parse", "HEAD")

    def test_a_pull_request_still_fails_after_a_clean_commit_is_pushed_on_top(self):
        self.git("switch", "-q", "-c", "topic")
        self.write("Docs/a.md", b"\x08rief\n")
        first = self.commit("corrupt")
        self.write("Docs/b.md", "clean\n")
        self.commit("unrelated")
        self.git("switch", "-q", "main")
        self.write("Src/other.py", "y = 2\n")
        self.commit("main moves on")
        self.publish_main()
        merge = self.pull_request_merge("main")
        # the synchronize event's `before` is the previous head, which the workflow drops
        status, out = self.run_check(self.range_for(merge, "refs/pull/7/merge"))
        self.assertEqual(status, 1, out)
        self.assertIn("Docs/a.md:1: error: raw control byte 0x08", out)
        # what passing that `before` would have done: the earlier bad commit goes unchecked
        status, out = self.run_check(self.range_for(merge, "refs/pull/7/merge", before=first))
        self.assertEqual(status, 0, out)

    def test_a_pull_request_is_not_blamed_for_its_base_branch(self):
        self.git("switch", "-q", "-c", "develop")
        self.write("Docs/old.md", b"\x08rief\n")
        self.commit("develop's own history")
        self.git("update-ref", "refs/remotes/origin/develop", "develop")
        self.git("switch", "-q", "-c", "topic")
        self.write("Docs/b.md", "clean\n")
        self.commit("clean")
        merge = self.pull_request_merge("develop")
        status, out = self.run_check(self.range_for(merge, "refs/pull/8/merge",
                                                    base_ref="develop"))
        self.assertEqual(status, 0, out)

    def test_a_clean_push_passes(self):
        self.write("Src/a.cs", "/// <summary>\\brief</summary>\r\n\tclass A { }\n")
        sha = self.commit("clean")
        status, out = self.run_check([f"{self.base}..{sha}"])
        self.assertEqual(status, 0, out)

    def test_a_nul_in_a_markdown_file_fails_with_its_file_and_line(self):
        self.write("Docs/README.md", b"# Title\n\nC:\\Data\\EMU-1\x00\\image.bin\n")
        sha = self.commit("corrupt")
        status, out = self.run_check([f"{self.base}..{sha}"])
        self.assertEqual(status, 1)
        self.assertIn("Docs/README.md:3: error: raw control byte 0x00", out)

    def test_the_line_is_a_github_annotation_under_actions(self):
        self.write("Src/a.py", b"# \x08rief\n")
        sha = self.commit("corrupt")
        with mock.patch.dict(os.environ, {"GITHUB_ACTIONS": "true"}):
            status, out = self.run_check([f"{self.base}..{sha}"])
        self.assertEqual(status, 1)
        self.assertIn("::error file=Src/a.py,line=1::Src/a.py:1: raw control byte 0x08", out)

    def test_every_listed_extension_is_checked_whatever_its_case(self):
        for path in ("a.c", "b.cpp", "c.h", "d.hpp", "e.cs", "f.py", "g.md", "H.CS"):
            self.write(f"Src/{path}", b"\x08\n")
        sha = self.commit("corrupt")
        status, out = self.run_check([f"{self.base}..{sha}"])
        self.assertEqual(status, 1)
        self.assertEqual(out.count(": error:"), 8, out)

    def test_other_files_may_hold_control_bytes(self):
        self.write("Data/RxData.txt", b"\x00\x01\x1b data\n")
        self.write("Data/frame.bin", b"\x08\x0c\n")
        sha = self.commit("data")
        status, out = self.run_check([f"{self.base}..{sha}"])
        self.assertEqual(status, 0, out)

    def test_a_utf16le_source_passes(self):
        self.write("Src/resource.h", b"\xff\xfe" + "#define IDC_OK 1\r\n".encode("utf-16-le"))
        sha = self.commit("utf-16 resource.h")
        status, out = self.run_check([f"{self.base}..{sha}"])
        self.assertEqual(status, 0, out)

    def test_touching_a_corrupted_file_reports_its_old_corruption(self):
        self.write("Src/a.py", b"# \x08rief\n")
        before = self.commit("corrupt")
        self.write("Src/a.py", b"# \x08rief\nx = 2\n")
        sha = self.commit("edit")
        status, out = self.run_check([f"{before}..{sha}"])
        self.assertEqual(status, 1)
        self.assertIn("Src/a.py:1:", out)

    def test_an_untouched_corrupted_file_is_not_blamed_on_a_push(self):
        self.write("Src/a.py", b"# \x08rief\n")
        before = self.commit("corrupt")
        self.write("Src/b.py", "y = 1\n")
        sha = self.commit("unrelated")
        status, out = self.run_check([f"{before}..{sha}"])
        self.assertEqual(status, 0, out)

    def test_a_tree_scan_finds_every_corrupted_file(self):
        self.write("Src/a.py", b"# \x08rief\n")
        self.commit("corrupt")
        self.write("Src/b.py", "y = 1\n")
        self.commit("unrelated")
        status, out = self.run_check(["--tree", "HEAD"])
        self.assertEqual(status, 1)
        self.assertIn("Src/a.py:1:", out)
        self.assertEqual(self.run_check(["--tree", self.base])[0], 0)

    def test_many_bad_lines_in_one_file_are_capped(self):
        limit = control_bytes.MAX_LINES_PER_FILE
        self.write("Src/a.py", b"\x08\n" * (limit + 5))
        sha = self.commit("corrupt")
        status, out = self.run_check([f"{self.base}..{sha}"])
        self.assertEqual(status, 1)
        self.assertEqual(out.count("raw control byte"), limit + 1, out)   # + the "more" line
        self.assertIn("and 5 more lines", out)

    def test_a_merge_does_not_recheck_what_it_takes_from_main(self):
        self.git("switch", "-q", "-c", "topic")
        self.write("Src/b.py", "y = 1\n")
        self.commit("topic")
        self.git("switch", "-q", "main")
        self.write("Src/a.py", b"# \x08rief\n")
        self.commit("corrupt on main")
        self.git("switch", "-q", "topic")
        before = self.git("rev-parse", "HEAD")
        self.git("merge", "-q", "--no-edit", "main")
        sha = self.git("rev-parse", "HEAD")
        status, out = self.run_check([f"{before}..{sha}", "^main"])
        self.assertEqual(status, 0, out)

    def test_a_later_commit_that_puts_the_escape_back_clears_it(self):
        self.write("Src/a.py", b"# \x08rief\n")
        self.commit("corrupt")
        self.write("Src/a.py", b"# \\brief\n")
        sha = self.commit("repair")
        status, out = self.run_check([f"{self.base}..{sha}"])
        self.assertEqual(status, 0, out)

    def test_a_later_commit_that_deletes_the_file_clears_it(self):
        self.write("Src/a.py", b"# \x08rief\n")
        self.commit("corrupt")
        (self.root / "Src/a.py").unlink()
        sha = self.commit("delete")
        status, out = self.run_check([f"{self.base}..{sha}"])
        self.assertEqual(status, 0, out)

    def test_a_repair_on_one_side_of_a_merge_clears_it(self):
        self.git("switch", "-q", "-c", "topic")
        self.write("Src/a.py", b"# \x08rief\n")
        self.commit("corrupt")
        self.write("Src/a.py", b"# \\brief\n")
        self.commit("repair")
        self.git("switch", "-q", "main")
        self.write("Src/b.py", "y = 1\n")
        self.commit("main moves on")
        self.git("merge", "-q", "--no-edit", "topic")
        sha = self.git("rev-parse", "HEAD")
        status, out = self.run_check([f"{self.base}..{sha}"])
        self.assertEqual(status, 0, out)

    def test_a_push_that_only_deletes_reads_nothing(self):
        (self.root / "Src/base.py").unlink()
        sha = self.commit("delete")
        status, out = self.run_check([f"{self.base}..{sha}"])
        self.assertEqual(status, 0, out)
        self.assertIn("0 source file versions checked", out)

    def test_a_symlink_is_not_read(self):
        target = subprocess.run(["git", "hash-object", "-w", "--stdin"], input=b"\x08rief.py",
                                check=True, capture_output=True).stdout.decode().strip()
        self.git("update-index", "--add", "--cacheinfo", f"120000,{target},Src/link.py")
        self.git("commit", "-q", "-m", "symlink")
        sha = self.git("rev-parse", "HEAD")
        status, out = self.run_check([f"{self.base}..{sha}"])
        self.assertEqual(status, 0, out)
        self.assertEqual(self.run_check(["--tree", sha])[0], 0)

    def test_annotation_properties_are_escaped(self):
        self.write("Src/a,b%.py", b"# \x08rief\n")
        sha = self.commit("corrupt")
        with mock.patch.dict(os.environ, {"GITHUB_ACTIONS": "true"}):
            status, out = self.run_check([f"{self.base}..{sha}"])
        self.assertEqual(status, 1)
        self.assertIn("::error file=Src/a%2Cb%25.py,line=1::Src/a,b%25.py:1: raw control", out)

    def test_a_missing_object_ends_the_check_with_a_message(self):
        with self.assertRaises(SystemExit) as raised:
            control_bytes.blob_contents(["1" * 40])
        self.assertIn("missing", str(raised.exception))

    def test_a_path_the_console_cannot_encode_is_still_reported(self):
        self.write("Src/\u65e5\u672c a.py", b"# \x08rief\n")
        sha = self.commit("corrupt")
        script = pathlib.Path(control_bytes.__file__)
        env = dict(os.environ, PYTHONIOENCODING="cp1252")
        result = subprocess.run([sys.executable, str(script), "check", f"{self.base}..{sha}"],
                                capture_output=True, env=env)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn(b"a.py:1: error: raw control byte 0x08", result.stdout)
        self.assertNotIn(b"Traceback", result.stderr)

    def test_no_revisions_is_refused(self):
        with self.assertRaises(SystemExit):
            control_bytes.main(["control_bytes.py", "check"])


if __name__ == "__main__":
    unittest.main()
