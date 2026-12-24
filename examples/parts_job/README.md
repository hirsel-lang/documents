# The whole parts job

The job behind [the parts inventory](../parts_inventory/), with real readers. It reads the weights of
spare parts from a PDF or a photo and checks them in a workbook. A model says what to read. The job
shows it regions of pages and blocks of cells, and accepts an amount only if it stands behind the
evidence that the model names. Nothing goes over a network: the model's replies are recorded files in
[`../parts_inventory/cases`](../parts_inventory/cases/), and so are the inputs.

It uses `pdf_host`, `workbook` and `xlsx` from this repository, `llm`, `jsonschema`, `image_core`,
`image_heif` and `effect` at pinned commits of their public repositories, and `store` with its blobs
from the toolchain.

## Test it

You need Linux x86-64 with kernel 6.2 or newer, Landlock, unprivileged user namespaces and bubblewrap
as `/usr/bin/bwrap`; Bash, GNU make, a C compiler with static glibc, Git, curl and Python 3; and
`hirsel` at the seed that [the workflow](../../.github/workflows/laws.yml) names. From the root:

```bash
make -C examples/parts_job check
```

This builds the PDF reader and the isolation launcher from their pinned sources, then the programs and
their policies for this checkout, and runs the laws twice. Each time it has to end with

```text
test result: 23 passed, 0 failed, 0 timed out, 0 cached, 0 not run
```

and before that it says which isolation launcher it uses and where it came from.

The first run fetches and compiles PDFium: allow a quarter of an hour with eight cores and 6 GB in
`target/`. The network is used only to fetch pinned sources: PDFium's, the launcher's and those of the
locked packages.

| Variable | Meaning |
| --- | --- |
| `HIRSEL` | the compiler, `hirsel` by default |
| `HIRSELFLAGS` | how it finds the locked packages: `--locked`, or `--frozen --package-store DIR` offline |
| `HIRSEL_CONFINE` | an installed launcher; otherwise the one of the toolchain, or without that one built from source |

## Choose laws

`make -s -C examples/parts_job tests` prints the arguments of `hirsel test`: the package, the
filter `parts_reading@1/laws/` and the grants. For one law put `--exact` and its full name in the place
of `--filter` and its value, for example `--exact local/parts_reading@1/laws/restart_after_crop`. After
a change to the sources run `make -C examples/parts_job programs` first: the laws start the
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
repository or its checks. The photo is `heic/label.heic`, the picture of `label.jpg` saved by pillow-heif. With cmake installed:

```bash
make -C examples/parts_job heic
```

This fetches and builds them from the pinned sources of
[image_heif](https://github.com/hirsel-lang/codecs/tree/31e41c5a784e1f9d7b6f0fd2d03f9b2f37c6382f/image_heif)
and runs the module `heic_laws` in both modes: 3 passed each time. Check the patent and licence terms
for HEVC before you pass the built reader on.
