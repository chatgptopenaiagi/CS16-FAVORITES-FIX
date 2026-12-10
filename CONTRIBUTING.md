# Contributing

Installer changes must exercise both native GUI targets and both CLI architectures. Run the interruption test with its matching build-tree probe. Use synthetic Steam metadata and stage mutations in disposable folders. [Installer tests](docs/TESTING.md)

Start from a branch of the private repository and read [the engineering constraints](AGENTS.md). Use a temporary game-shaped directory containing a synthetic `config/serverbrowser.vdf`. Model addresses with documentation ranges such as `192.0.2.0/24`.

For parser changes, describe the accepted bytes, field-preservation behavior, status codes and effect on existing callers. Add a test for any regression the current suite misses. For a writer change, include byte-level checks for tabs, structural CRLF and BOM handling. Exercise both machine architectures when changing the native boundary.

Run the build, native tests, Python suites and file-operation tests. Record which private fixtures were available and which checks skipped. Review the staged file list before committing. A package change needs a freshly generated runtime manifest. Refresh the source manifest after staging intended additions and removals. [Build](docs/BUILD.md) · [Testing](docs/TESTING.md)

Include the commands and actual results in a change request. Keep third-party binaries, private configuration, generated previews, logs and backups outside the commit.
