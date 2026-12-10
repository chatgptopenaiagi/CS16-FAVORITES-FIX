# Changelog

## 1.2.0 — CSFIX-001, 2026-12-10

- Preserves optional `gamedir` and `accountid` values in retained favorites and every history entry. An unsupported field rejects the entire document, including a field encountered in a duplicate favorite.
- Replaces repeated scans of previously parsed records with a set of numeric endpoints. An undersized caller buffer receives the required counts and stays intact.
- Validates the generated display name length for a newly imported address. Preserves opaque bytes in existing names.
- Builds architecture-named DLLs and matching import libraries with MSVC. Adds native caller tests, Python regression suites, a Windows Actions workflow and SHA-256 manifests.
- Adds verified external installation, digest-bound preview/apply and reversible backup restoration. Private captures and address lists stay local.
- Preserves C ABI version 1. The updated metadata policy changes output for older imports containing optional fields.

## 1.1 — supplied baseline

- Added support for names up to 64 bytes, high bytes, embedded line breaks and non-NUL control characters.
- Supplied x86 and x64 DLLs, an external importer and a 74-check regression suite.
- Retained four required properties and deliberately omitted the older importer's `gamedir` and `accountid` fields when rewriting files.
