# Actisense SDK

Welcome to the Actisense Software Development Kit Repository

This SDK is Open source and licensed under a simple MIT license.

- [Documentation](docs/README.md)

## Contributing to the documentation

Before submitting documentation changes, run the automated checks (links,
internal references, public-API symbol drift):

```
python tools/docs-checks/check_docs.py
```

See [tools/docs-checks/README.md](tools/docs-checks/README.md) for details.
The same checks run in CI on every pull request.

## Control bytes in source files

Every push and pull request runs `.github/workflows/control-bytes.yml`. It fails when a commit
writes a `*.c *.cpp *.h *.hpp *.cs *.py *.md` file holding a byte below 0x20 other than TAB,
LF and CR. Such a byte is almost always an escape that lost its backslash to a tool that
strips one level of them (a shell heredoc, `python -c`): `\brief` becomes 0x08 followed by
`rief`, and `\0` becomes a NUL. Files starting with the UTF-16LE byte-order mark (`FF FE`)
are skipped. To fix a reported line, put the escape back; a commit on top clears the failure.

Run the check before submitting changes, from the repository root. In a clone of a fork,
use the remote that points at this repository (often `upstream`) in place of `origin`:

```
python .github/scripts/control_bytes.py check origin/main..HEAD
python .github/scripts/control_bytes.py check --tree HEAD
python -m unittest discover -s .github/scripts/tests
```

The first checks the files your commits write, the second every source file in the tree, and
the third runs the checker's own tests.
