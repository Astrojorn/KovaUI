# Rich block documents (0.14.0)

RichDocument is an optional Kova-owned block collection (maximum 1,048,576 UTF-8 bytes of committed text, up to 1024 blocks, each no more than the existing 4096-byte TextEdit limit). Formatting maps are owned per block. Only an active block is instantiated as a TextEdit, drawn and exposed to UIA; no giant native text layout or document-wide UIA snapshot. The collection does not claim arbitrary continuous editing across block boundaries.

## API

RichDocument.new(), block_count(), byte_count(), block_text(index), block_editor(index), append_text(text), append_editor(editor), replace_editor(index,editor), remove_last(), matches_editor(index,editor). Indexes are zero-based. Invalid lookup returns null, over-limit/malformed mutation returns false without changing document. An editor obtained from block_editor is a detached rich editor; commit it with replace_editor. Uncommitted IME preedit is not persisted. Existing TextEdit history is per active editor instance; switching blocks reconstructs it.

## File format

KUIDOC1 is canonical length-prefixed UTF-8. ASCII header KUIDOC1 LF, decimal block count LF; for each block: decimal byte length LF, exact text bytes LF, decimal style-run count LF, then each run length LF and flags 0..7 LF. Runs cover all bytes exactly, never split extended graphemes, adjacent equal flags must merge, and LF delimiters are strict. Empty block has zero runs. Parser rejects invalid UTF-8, control text that would normalize, counts, overflow, malformed runs, trailing bytes and data above 6 MiB. No scripting, external links, path metadata or embedded objects. The styled text remains a bounded, independently owned block.

RichDocument.encode()/decode(data) are deterministic. save(path,io) uses std::fs.Draft (write sibling draft then sync/replace), preserving old bytes on pre-rename failure; a directory-sync error after rename can mean replacement occurred. load(path,io) bounds input and returns null for malformed documents or IoError for I/O. No auto-save and no hidden data sent externally.

## Demo

Run document.exe, type a .kuidoc path in the path field, or launch with --file "path.kuidoc". Previous/Next/Add switch or create blocks, Save commits and writes, Load opens (requires second click to discard dirty edits), unknown existing path requires second Save before overwrite. Invalid loads preserve current document. Formatting buttons and Ctrl+B/I/U target active block. Its own UIA identity changes between blocks and on load; path field is not exposed. Esc warns once with unsaved changes; native close button still closes without confirmation, so save first. Documents and test fixtures are entirely local.
