# Documents

Hirsel libraries for reading documents. Each directory under `packages/` contains a separate package.

| Package | Purpose |
| --- | --- |
| [hirsel.ai/docx](packages/docx/) | Word document blocks, runs, tables and tracked changes |
| [hirsel.ai/numbers](packages/numbers/) | Single-file Numbers archives, IWA records and Protobuf fields |
| [hirsel.ai/opc](packages/opc/) | Office package content types and relationships |
| [hirsel.ai/pdf](packages/pdf/) | PDF frame bodies, page facts and region geometry |
| [hirsel.ai/pdf_host](packages/pdf_host/) | Isolated PDF sessions for page facts, text and rendering |
| [hirsel.ai/workbook](packages/workbook/) | Spreadsheet cell facts, A1 addresses and bounded selections |
| [hirsel.ai/xls](packages/xls/) | Older binary Excel workbooks (`.xls`) |
| [hirsel.ai/xlsx](packages/xlsx/) | Streaming Office Open XML worksheet selections |

Run `hirsel test packages/<name> --all` from the workspace root.

[The parts inventory](examples/parts_inventory/) is a whole offline job that uses these packages:
a scripted model reads a PDF, a workbook and a photo through isolated readers.

For untrusted PDFs use the [isolated session host](packages/pdf_host/README.md#linux-launch).
Both host isolation (`run`) and operator-provided container isolation (`verify`)
have been tested on Linux x86-64. ARM64 qualification is still open.
Refuse untrusted files on macOS and Linux before 6.2. Direct helper runs
have no isolation and require trusted files.
