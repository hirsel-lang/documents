# Builds the static PDF worker for Linux x86-64 from its pinned sources, see PDFIUM.md.
# Run from the repository root: make -f pdf/Makefile
SHELL := bash
.SHELLFLAGS := -euo pipefail -c
.ONESHELL:

PDFIUM ?= target/pdfium
JOBS ?= $(shell nproc)
DEPOT_TOOLS := f16280dcfa3b87960a46ddd57f019f0f6a66c683
REVISION := 5f9b5daac01fad24c0d6604d120922ce10a7b910
ARGS := use_glib=false use_siso=false is_debug=false treat_warnings_as_errors=false \
    is_component_build=false pdf_is_standalone=true pdf_is_complete_lib=true \
    pdf_use_partition_alloc=false pdf_enable_v8=false pdf_enable_xfa=false pdf_use_skia=false \
    symbol_level=0

src := $(PDFIUM)/src
kept := $(PDFIUM)/$(REVISION)

target/pdf: pdf/worker.c pdf/frames.c pdf/frames.h $(kept)/built
	$(CC) -B$(kept)/bin/ -fuse-ld=lld -Wl,--threads=2 -I$(kept)/public \
	    -O2 -Wall -Wextra -Werror -std=c11 -static pdf/worker.c pdf/frames.c \
	    $(kept)/libpdfium.a $(kept)/libc++.a $(kept)/libc++abi.a -lm -pthread -o $@
	chmod 0555 $@

# The only step that uses the network. A folder that a failed attempt left has to go first.
.PHONY: fetch
fetch: $(src)/fetched
.SECONDARY: $(src)/fetched
$(src)/fetched:
	mkdir -p $(PDFIUM)
	mkdir $(src)
	cd $(src)
	git clone -q https://chromium.googlesource.com/chromium/tools/depot_tools.git
	git -C depot_tools checkout -q --detach $(DEPOT_TOOLS)
	export PATH="$$PWD/depot_tools:$$PATH" DEPOT_TOOLS_UPDATE=0
	gclient config --custom-var checkout_configuration=minimal --unmanaged \
	    https://pdfium.googlesource.com/pdfium.git
	gclient sync --no-history --revision pdfium@$(REVISION)
	test "$$(git -C pdfium rev-parse HEAD)" = $(REVISION)
	touch fetched

# Everything the link needs. The sources can go afterwards.
$(kept)/built: $(src)/fetched
	mkdir -p $(kept)/bin
	kept=$$(realpath $(kept))
	export PATH="$$(realpath $(src))/depot_tools:$$PATH" DEPOT_TOOLS_UPDATE=0
	cd $(src)/pdfium
	buildtools/linux64/gn gen out/Static --args='$(ARGS)'
	third_party/ninja/ninja -C out/Static -j$(JOBS) pdfium libc++ libc++abi
	cp out/Static/obj/libpdfium.a "$$kept"
	# These two archives only name their objects.
	for lib in libc++ libc++abi; do
	    find out/Static/obj/buildtools/third_party/$$lib/$$lib -name '*.o' -print0 | sort -z |
	        xargs -0 ar qc "$$kept/$$lib.a"
	done
	cp -R public "$$kept"
	cp -L third_party/llvm-build/Release+Asserts/bin/ld.lld "$$kept/bin"
	touch "$$kept/built"
