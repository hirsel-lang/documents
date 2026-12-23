# Parts inventory

A job reads the weights of spare parts from a PDF or a photo and checks them in a workbook. A model
says what to read. The job shows it regions of pages and blocks of cells, and accepts an amount only
if it stands behind the evidence that the model names. Everything here is made up, and nothing goes
over a network: the model's replies are files in `cases/`.

It uses `pdf_host`, `workbook` and `xlsx` from this repository, `llm`, `jsonschema`, `image_core`,
`image_heif` and `effect` at pinned commits of their public repositories, and `store` with its blobs
from the toolchain.

## Run it

You need Linux x86-64 with kernel 6.2 or newer, Landlock, unprivileged user namespaces and bubblewrap
as `/usr/bin/bwrap`; Bash, GNU make, a C compiler with static glibc, Git, curl and Python 3; and
`hirsel` at the seed that [the workflow](../../.github/workflows/laws.yml) names. From the root:

```bash
make -C examples/parts_inventory check
```

This builds the PDF reader and the isolation launcher from their pinned sources, then the programs and
their policies for this checkout, and runs the laws twice. Each time it has to end with

```text
test result: 23 passed, 0 failed, 0 timed out, 0 cached, 0 not run
```

The first run fetches and compiles PDFium: allow a quarter of an hour with eight cores and 6 GB in
`target/`. The network is used only to fetch pinned sources: PDFium's, the launcher's and those of the
locked packages.

| Variable | Meaning |
| --- | --- |
| `HIRSEL` | the compiler, `hirsel` by default |
| `HIRSELFLAGS` | how it finds the locked packages: `--locked`, or `--frozen --package-store DIR` offline |
| `HIRSEL_CONFINE` | an installed launcher; otherwise the toolchain's, or one built from source |

## Choose laws

`make -s -C examples/parts_inventory tests` prints the arguments of `hirsel test`: the package, the
filter `parts_reading@1/laws/` and the grants. For one law put `--exact` and its full name in the place
of `--filter` and its value, for example `--exact local/parts_reading@1/laws/restart_after_crop`. After
a change to the sources run `make -C examples/parts_inventory programs` first: the laws start the
built programs.

## Isolation

The PDF reader never runs in the job's process and never without isolation. Both ways are tested:

- `make run` lets the launcher isolate the reader by itself, with Landlock and a call filter.
- `make verify` puts [an operator's container](container/enter.c) around the launcher, which checks it
  before the reader gets a byte.

Each installs its mode in `target/`, so the two can't run at the same time in one checkout. A machine
that can't isolate fails the laws; none is skipped. `missing_isolation_sends_nothing_and_keeps_the_job`
breaks the isolation in four ways and wants a refusal. `no_reader_outlives_its_attempt` looks for the
reader's processes after a deadline and after the job was killed.

What the readers promise for files from strangers is said in [the root README](../../README.md) and in
[pdf_host](../../packages/pdf_host/README.md); this example adds nothing to it.

## Where the expected values come from

Each law names the bug it is for and its oracle. The inputs were made for this example, and no reader
of the job had a part in the expected values, except that PDFium also drew the picture of page 3:

| File | Made how | What it proves |
| --- | --- | --- |
| `parts.pdf` | composed without a PDF library: three pages, Helvetica, no metadata | page 3 holds the three weights, page 2 has no text |
| `page-3-part.png` | page 3 drawn at 3 pixels per point by PDFium through pypdfium2 5.16.0, then cut to 55–100 % across and 10–50 % down | the region that the model sees |
| `stock.xlsx` | composed without a spreadsheet library: cells, formulas, a hidden row, a merge | what stands in each cell |
| `label.jpg` | drawn with Pillow 12 in its built-in font, stored turned with EXIF orientation 6 | where the dark pixels of one amount lie upright |
| `reply-1.json`, `reply-2.json` | composed for the example, no model was asked | the calls and the answer of the model |
| `request-chat.json`, `request-messages.json` | composed after the two public API formats, with the picture left out | the request that follows the calls |
| `label.heic` | the picture of `label.jpg`, by pillow-heif | as for `label.jpg` |

## Programs

| Folder | What it is |
| --- | --- |
| `job` | the job: sources, limits, calls, evidence, amounts, and its state on disk |
| `read` | the real readers behind the job's calls, and the laws |
| `step` | takes a job in and does its steps, one per command |
| `resume` | goes on with a job; it has no decoder and may start no program |
| `replay` | replays a finished job without network, readers or child processes |
| `errand` | the job's other effects |
| `serve`, `wire` | the line between a job's process and the process that watches it |
| `door` | stands in the launcher's place, counts the starts and breaks some of them |

The laws are the observer: they start these programs, answer what they ask for, kill them between two
steps and compare what was asked with their own list.

## HEIC, on request

The same laws for a HEIC photo need a reader with libheif and libde265, which are not part of this
repository or its checks. With cmake installed:

```bash
make -C examples/parts_inventory heic
```

This fetches and builds them from the pinned sources of
[image_heif](https://github.com/hirsel-lang/codecs/tree/f4b483dfd35ed71b38d447f06bb429c2a06ee085/image_heif)
and runs the module `heic_laws` in both modes: 3 passed each time. Check the patent and licence terms
for HEVC before you pass the built reader on.
