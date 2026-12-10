# Security

The v1.3 installer runs with the caller's privileges. Its distribution ZIP has a full payload manifest and a private release checksum list. Native backups are verified before target replacement. A digest in a backup filename detects accidental changes; an attacker with directory write access can change both bytes and filename. Use a trusted directory and trusted backup. [Recovery guarantees and limits](docs/INSTALLER.md)

Report a security concern privately to the repository owner, `chatgptopenaiagi`, through an access-controlled channel. Include the commit, architecture, failing operation and a minimal synthetic example. Keep game captures, personal server lists, backup files, machine paths, credentials and raw control-character names out of reports.

The native API accepts caller-provided byte spans. Callers must provide valid, disjoint storage for the declared lengths and count pointers. The parser bounds sizes and counts, validates the supported schema and returns a status code. Display arbitrary name bytes through an escaped representation.

Use a trusted checkout or a package from a verified commit. `SHA256SUMS` detects file changes relative to that manifest. The manifest travels with the package and depends on the same trust source. The Windows binaries are unsigned. The PowerShell tools run with the current user's filesystem permissions.

Local changes require control of the target directory. CSFIX serializes cooperating writers, checks hashes before replacement and checks the preimage backup afterward. Close the game and other VDF editors before apply or restore. Process detection recognizes three common executable names. An unrelated program with write access can still change or rename files independently.

The repository distributes project-built libraries and synthetic tests. Game DLLs, authentication, executable patching, protection components and matchmaking interfaces are outside its scope.
