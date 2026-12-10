# Architecture and native API

The program has two boundaries. The native library transforms byte buffers in memory. PowerShell resolves an explicit installation, reads bounded files, verifies the package and manages replacement and recovery.

## From input to output

1. A forward reader accepts quoted tokens, braces and four ASCII separators. It validates each record, including later favorites with an address already seen.
2. Records hold views of input bytes. A set of numeric IPv4/port pairs selects the first favorite for each endpoint. Vectors preserve the order of retained favorites and the complete history. The caller's input storage stays live for the duration of a call.
3. The list parser appends unseen endpoints. The writer emits fields in a fixed order and generates consecutive IDs per section. The core stages the result in owned memory before copying to the caller's buffer.
4. The importer sizes, writes and reparses the result. It checks counts, byte length and digest. Apply stages a same-directory file, flushes it, requests filesystem replacement with a backup and checks both files. [File.Replace](https://learn.microsoft.com/en-us/dotnet/api/system.io.file.replace)

For `n` records and list tokens, set insertion costs `O(log n)` per endpoint. Parsing and serialization otherwise scale with bytes read and written. Limits apply before parsing large inputs and during serialization. Storage includes the output string, the endpoint set and record views. Dynamic allocations stay inside the DLL.

## Calling ABI 1

Include `src/favorites.h`. Link the matching architecture's import library, or load the two exact symbol names dynamically. Windows uses the C calling convention `__cdecl`. A Python caller uses `ctypes.CDLL`. On Windows, `unsigned` arguments and results are 32-bit.

- `cs16_abi_version()` returns `1`.
- `cs16_merge(vdf, vdf_len, servers, servers_len, output, cap, written, favorites, history)` returns an integer status. Byte lengths exclude any string terminator.
- First call with `output = NULL` and `cap = 0`. Allocate `written` bytes and call again with the same input. On success, consume exactly `written` bytes. The buffer has no appended NUL.
- A zero-length server list may have a null pointer. Supply all three count pointers and a non-null VDF pointer. Treat inputs as immutable and provide disjoint, valid storage. The callable functions retain no state between invocations.

| Code | Meaning | Caller action |
| --- | --- | --- |
| 0 | Success | Use the byte length and counts |
| 1 | Invalid pointer/length combination | Correct the call |
| 2 | Invalid VDF syntax, schema or value | Retain the source and inspect an escaped copy |
| 3 | Invalid server list or generated name | Correct the list |
| 4 | Output buffer too small | Allocate the reported size and retry |
| 5 | Size/count limit or allocation failure | Reduce the workload |

Valid count pointers are cleared before input validation. Code 4 reports the required counts. Output is copied only on successful serialization into a sufficiently large buffer. A compiled caller example lives in [the native smoke test](../tests/abi_smoke.cpp).

## File ownership

Each changed apply or restore gets a fresh backup name. A same-target lock serializes CSFIX writers. The utility checks that the current target still has the digest read during analysis, then verifies the saved preimage. Other programs do not participate in this lock. The installer publishes a verified package to a new external tools directory. No part of the native API loads a game module.
