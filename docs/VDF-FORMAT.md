# Accepted VDF format

The v1.3 installer accepts this same complete schema for VDF imports. It appends unseen donor favorites with their recognized metadata, preserves destination history and reports how many donor history records it excluded. TXT imports create default metadata as described below.

The input consists of one quoted `filters` root with exactly one `favorites` object and one `history` object in either order. ASCII keys are case insensitive. Record IDs are quoted unsigned decimal values. The writer regenerates them from zero independently in each section.

| Record key | Input and output behavior |
| --- | --- |
| `name` | Required, 0–64 bytes. Preserves spaces, CR, LF, TAB, DEL, other non-NUL controls and high bytes, including sequences that are invalid UTF-8. |
| `address` | Required, four decimal IPv4 octets and a decimal port in 1–65535. Numeric comparison ignores leading zeros. Existing textual spelling survives. |
| `lastplayed`, `appID` | Required, decimal integers in 0–4294967295. Their original digit strings survive. |
| `gamedir`, `accountid` | Optional scalar strings. Empty and populated values survive. Bytes below 32 and DEL are rejected. |

A record can contain each recognized key once. Unknown keys, additional sections, duplicate sections, nested property objects and trailing tokens reject the complete operation. A literal double quote terminates a quoted token. NUL, comment syntax and quote-escape syntax are unsupported. A backslash inside a value is an ordinary byte.

## Separators and encoding

The reader accepts ordinary space, TAB, CR and LF outside quotes and recognizes an optional UTF-8 BOM at byte zero. The writer emits actual TAB (`09`), structural CRLF (`0D 0A`), and no BOM. Values are byte slices, so an embedded LF inside a quoted name remains a lone LF. The bytes between a property key and its value are `22 09 22` (closing quote, TAB, opening quote).

## Merging

Favorites keep the first record for each numeric endpoint. Later occurrences are still validated. History retains order, duplicate endpoints and metadata. New favorites follow existing favorites in first-list-occurrence order. A new record uses the address token as both address and name, with `lastplayed` and `appID` set to `0`. An excessively zero-padded token that would make a new display name exceed 64 bytes is rejected. The server list uses the same four ASCII separators and takes numeric endpoints only.

The VDF input and output are each limited to 4 MiB. The list is limited to 128 KiB and 4,096 tokens, including duplicates. Each input section and the merged favorites section are limited to 4,096 records.
