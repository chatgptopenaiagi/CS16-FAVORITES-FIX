# Research history

During CSFIX-002, read-only inspection found a compatible game-local `config/serverbrowser.vdf` in both example installations. One had a second compatible `config/rev_ServerBrowser.vdf` with different favorite and history counts. The two `platform/config/ServerBrowser.vdf` files failed the favorites schema. The installer therefore reports each candidate separately and validates its bytes before offering an operation. [Discovery evidence](DIRECTORY-DISCOVERY.md)

## Reported diagnosis

The original investigation used Dependencies and Ghidra to inspect a legacy Counter-Strike server browser. The investigator reported that its tokenizer recognized TAB, CR and LF as separators outside quoted tokens and did not recognize an ordinary space in that role. A VDF that a more permissive reader accepted could therefore lose visible favorites in that browser. This finding applies to the investigated installation. CSFIX-001 inherited the finding and did not repeat disassembly.

The engineering response was a separate storage engine. Its reader accepts both space-separated and tab-separated input. Its writer emits actual tabs and structural CRLF while preserving the original bytes inside values. It exposes two storage functions through a small native ABI.

## From v1.0 to v1.1

The supplied v1.1 report records that the previous version rejected an actual game VDF with status 2. v1.1 handled longer names, extended bytes and embedded controls. Its stored report recorded 74 successful checks. The user also reported native x64 execution, 98 unique favorites and six history entries after a game cycle, and testing in a second installation. The v1.1 package documentation predates some of those user observations.

## CSFIX-001 evidence

The mission reproduced the original 74 counted checks on each supplied DLL in an architecture-matched Windows process. The reviewed implementation retained the four required fields and added preservation of the optional fields present in the older import. A private game capture and a previous-import fixture both yielded 98 favorites and six history entries. Tests compared property values in sequence and checked a second merge for byte stability.

The deployed-file experiment ran on an isolated copy. The user-reported in-game cycle and second-installation outcome remain historical evidence. This mission did not launch a live game, query a server, repeat reverse engineering, or test a Steam interface. [Detailed test scope](TESTING.md)
