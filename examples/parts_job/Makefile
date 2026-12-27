# Builds the readers, the programs and their policies for this checkout, and runs the laws.
#
#     make -C examples/parts_job check    # everything, see README.md
#     make -C examples/parts_job heic     # the HEIC reader, opt-in
SHELL := bash
.SHELLFLAGS := -euo pipefail -c
.ONESHELL:
MAKEFLAGS += --no-print-directory

HIRSEL ?= hirsel
# How Hirsel finds the locked packages. An offline build passes --frozen --package-store DIR.
HIRSELFLAGS ?= --locked
# An installed launcher to use. By default the toolchain's, or one built from the pinned sources.
HIRSEL_CONFINE ?=
HIRSEL_REVISION := e53f109959f56bf63b107b903ac2c7a58beebdcf
CODECS_REVISION := 75632c213cea623c366c6b22b9dfd651f9572ffd
HEIC ?=

root := $(abspath $(CURDIR)/../..)
here := examples/parts_job
out := $(CURDIR)/target
, := ,
readers := pdf$(if $(HEIC),$(,)heic)
module := $(if $(HEIC),heic_laws,laws)
system := /usr/lib/x86_64-linux-gnu
loaded := $(out)/native/lib/libheif.so.1 $(out)/native/lib/libde265.so.0 \
    $(system)/libstdc++.so.6 $(system)/libgcc_s.so.1 $(system)/libc.so.6 $(system)/libm.so.6

.PHONY: check heic build pdf programs policies run verify laws tests
check: build
	$(MAKE) run laws
	$(MAKE) verify laws

heic:
	$(MAKE) HEIC=1 check

build: pdf $(out)/launcher/hirsel-confine programs policies

pdf:
	$(MAKE) -C $(root) -f pdf/Makefile target/pdf

$(out)/launcher/hirsel-confine:
	mkdir -p $(@D)
	hirsel=$$(command -v $(HIRSEL))
	found='$(HIRSEL_CONFINE)'
	from=HIRSEL_CONFINE
	if [[ -z $$found ]]; then
	    from="the toolchain of $$hirsel"
	    env=$$("$$hirsel" env)
	    kit=$$(sed -n 's/^installed root: //p' <<< "$$env")
	    beside=$$(sed -n 's/^compiler: \(.*\)\/[^/]*$$/\1/p' <<< "$$env")
	    for at in {"$$beside","$$kit"}/{,toolchain/}libexec/hirsel/hirsel-confine; do
	        if [[ -x $$at ]]; then found=$$at; fi
	    done
	fi
	if [[ -z $$found ]]; then
	    from='the source of Hirsel at $(HIRSEL_REVISION)'
	    git clone -q --filter=blob:none --no-checkout https://github.com/hirsel-lang/hirsel.git $(out)/hirsel
	    cd $(out)/hirsel
	    git sparse-checkout set --cone runtime compiler core tools docs config proofs tools/toolchain-dist/images
	    git checkout -q --detach $(HIRSEL_REVISION)
	    seed_kit=$$(dirname "$$hirsel")
	    compiler_digest=$$("$$hirsel" --version | sed -n 's/^compiler //p')
	    printf '{"driver_digest":"%s","program_digest":"46053247c0985d17ed18fc9cde33e7a2f4f67aae0051785714064163f9871681"}\n' "$$compiler_digest" > "$$seed_kit/record.json"
	    HIRSEL_BIN="$$hirsel" tools/compiler-cycle programs "$$seed_kit" linux-x86_64 target/confine hirsel-confine
	    found=$$PWD/target/confine/hirsel-confine
	fi
	echo "$$found, from $$from" > $(@D)/origin
	install -m 555 "$$found" $@

programs: $(out)/incomplete policies
	$(MAKE) -j 3 $(addprefix program-,door step deployed resume errand replay)

rights := --dir . --grant Clock --grant Args --grant Stdout --grant Tasks --grant Random
program-door: rights := --grant Exec=host
program-step program-deployed program-resume program-errand: rights += --grant Stdin
program-step: rights += --grant 'InstalledExec=target/parts/door.hdata $(readers)'
program-deployed: rights += --grant 'InstalledExec=target/parts/job.hdata $(readers)'
program-%:
	cd $(root)
	$(HIRSEL) build $(here)/$(subst deployed,step,$*) --release $(HIRSELFLAGS) $(rights) $(if $(filter door,$*),--approve sha256:ef7fd8e81937862a38c247d03a58ce6d83117cbb704b79677aac0ee767c219c1,) -o $(out)/$*.new
	install -m 555 $(out)/$*.new $(out)/$*

$(out)/incomplete: container/enter.c
	mkdir -p $(@D)
	$(CC) -std=gnu11 -O2 -Wall -Wextra -Werror -static -o $@.new $<
	install -m 555 $@.new $@

# job.hdata lets the job start its readers through the launcher, door.hdata through the door in the
# launcher's place, and exec.hdata lets the laws start the programs. The build reads the first two from
# the root and a program reads them from its own folder, both by the same name.
policies: pdf $(if $(HEIC),$(out)/heic)
	mkdir -p $(out)/state $(root)/target/parts
	profile() { # name, program, argv0, the directory's name, argument lists
	    printf '("%s", Profile(image: "$(out)/%s", argv0: "%s", args: [%s], env: [], dirs: [("%s", "$(out)/state")])), ' "$$1" "$$2" "$$3" "$$5" "$$4"
	}
	reader() { # name, launcher, helper, the files it may read
	    local words='Any, Any, Any, Any, ' file
	    for file in "$${@:4}"; do words+="Lit(\"--read=$$file\"), "; done
	    profile "$$1" "$$2" hirsel-confine work "[$${words}Lit(\"--sha256=$$(digest "$$3")\"), Lit(\"--\"), Lit(\"$$3\")]"
	}
	readers() { # launcher
	    reader pdf "$$1" $(root)/target/pdf
	    $(if $(HEIC),reader heic "$$1" $(out)/heic $(loaded) /etc/ld.so.cache)
	}
	digest() { sha256sum "$$1" | cut -c 1-64; }
	policy() { printf 'exec_v1.Policy(profiles: [%s])\n' "$$1"; }
	policy "$$(readers hirsel-confine)" > $(root)/target/parts/job.hdata
	policy "$$(readers door)" > $(root)/target/parts/door.hdata
	install -D -m 444 -t $(out)/target/parts $(root)/target/parts/{job,door}.hdata
	policy "$$(
	    readers hirsel-confine
	    profile step step step state '[Lit("--hirsel-exec=target/parts/door.hdata $(readers)"), Any, Any]'
	    profile deployed deployed step state '[Lit("--hirsel-exec=target/parts/job.hdata $(readers)"), Any, Any]'
	    profile resume resume resume state '[Any, Any]'
	    profile errand errand errand state '[Any]'
	    profile replay replay replay state '[Any]'
	    profile door door door state '[Any, Any], [Any, Any, Any]'
	)" > $(out)/exec.hdata

# `run` isolates the reader by itself. In `verify` an operator does it, here container/enter.c.
run verify: $(if $(HEIC),$(out)/container/etc/ld.so.cache)
	echo "isolation launcher: $$(cat $(out)/launcher/origin)"
	install -m 555 $(if $(filter run,$@),$(out)/launcher/hirsel-confine,$(out)/incomplete) $(out)/hirsel-confine
	helper() { # helper, address space, CPU seconds
	    printf '{"mode": "$@", "path": "%s", "sha256": "%s", "memory_bytes": %s, "cpu_seconds": %s, "files": 16}' \
	        "$$1" "$$(sha256sum "$$1" | cut -c 1-64)" "$$2" "$$3"
	}
	{
	    printf '{"pdf": %s' "$$(helper $(root)/target/pdf 268435456 10)"
	    $(if $(HEIC),printf '$(,) "heic": {"helper": %s$(,) "read": [' "$$(helper $(out)/heic 1073741824 30)"
	    printf '"%s"$(,) ' $(loaded)
	    printf '"/etc/ld.so.cache"]}')
	    printf '}\n'
	} > $(out)/state/readers.json

# What `hirsel test` needs to choose and grant the laws, from the repository's root.
tests := $(here)/read --all --filter parts_reading@1/$(module)/ \
    --grant Tasks --grant Clock --grant Fs --grant Random \
    --grant 'Exec=$(here)/target/exec.hdata pdf' \
    --grant 'Exec=$(here)/target/exec.hdata door,step' \
    --grant 'Exec=$(here)/target/exec.hdata deployed,door' \
    --grant 'Exec=$(here)/target/exec.hdata door,replay,resume,step' \
    --grant 'Exec=$(here)/target/exec.hdata door,errand,resume,step'

laws:
	cd $(root)
	$(HIRSEL) test $(tests) -j 4 --test-timeout 300 --rerun $(HIRSELFLAGS)

tests:
	@echo "$(tests)"

# The HEIC reader and its two libraries, by the recipe of the codecs repository.
$(out)/heic:
	git clone -q --filter=blob:none --no-checkout https://github.com/hirsel-lang/codecs.git $(out)/codecs
	git -C $(out)/codecs checkout -q --detach $(CODECS_REVISION)
	cmake -S $(out)/codecs/image_heif/helper -B $(out)/heic-build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
	cmake --build $(out)/heic-build -j 4
	mkdir -p $(out)/native/lib
	install -m 444 $(out)/heic-build/native/lib/lib{heif.so.1,de265.so.0} $(out)/native/lib
	install -m 555 $(out)/heic-build/heic $@

# What the container of the HEIC reader holds: copies that nobody may execute, and a list of the
# libraries, because the loader finds nothing beside the reader without /proc.
$(out)/container/etc/ld.so.cache: $(out)/heic
	mkdir -p $(@D)
	for file in $(loaded); do install -D -m 444 "$$file" "$(out)/container$$file"; done
	printf '%s\ninclude /etc/ld.so.conf\n' $(out)/native/lib > $(out)/ld.conf
	/sbin/ldconfig -X -f $(out)/ld.conf -C $@
	chmod 444 $@
