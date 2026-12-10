# Engineering constraints
- Keep the installed game and all existing DLLs untouched; this core is called externally.
- Preserve current history and first-occurrence favorite metadata. Never silently discard unknown fields.
- Use actual tabs outside quoted values, CRLF and no BOM for the legacy writer.
- Run all tests after changes; test Windows runtime on an isolated copy before production use.
- Do not claim compatibility with revSrvBrowser.dll's CreateInterface or Steam internals.

## Repository maintenance

- Use fabricated addresses and names in committed tests. Keep private captures, import lists, previews and backups outside version control.
- Build and run the complete workflow in docs/TESTING.md. Record the compiler, process bitness and any skipped fixtures.
- Publish only project-built executables, DLLs and import libraries. Verify source, runtime and distribution SHA-256 manifests before publishing.
- Use a separate working copy for engineering changes. Keep each v1.1 baseline and each real game directory outside the build and test paths.
