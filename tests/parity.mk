# make parity: the port against the JSFX, run by ysfx (Apache-2.0), then the page and the plugin against it.
# `make -j3 parity` runs the three parts together.
YSFX_COMMIT = 5c3452fee62583aa3d1b7e877d0c758c4024af89
SYSTEM_LIBS = $(if $(filter Darwin,$(shell uname)),-framework Cocoa -framework Carbon,-ldl -lpthread)
# A checkout is made in NAME.part and renamed when it is complete; one that was interrupted goes on where it stopped.
CHECKOUT = git -C $@.part -c advice.detachedHead=false checkout -q FETCH_HEAD
.PHONY: parity parity-programs parity-page parity-plugin

# Two files of a very large repository: the rest is not downloaded
build/acid-jsfx:
	git init -q $@.part
	git -C $@.part config remote.origin.url https://github.com/chmaha/DSP-Ports-JSFX.git
	git -C $@.part sparse-checkout set --no-cone /LICENSE "/Plugin Ports/AcidReign.jsfx"
	git -C $@.part fetch -q --depth 1 --filter=blob:none origin "$$(cat reference/UPSTREAM_COMMIT)"
	$(CHECKOUT)
	mv $@.part $@

build/ysfx:
	git init -q $@.part
	git -C $@.part config remote.origin.url https://github.com/JoepVanlier/ysfx.git
	git -C $@.part fetch -q --depth 1 origin $(YSFX_COMMIT)
	$(CHECKOUT)
	git -C $@.part submodule -q update --init --depth 1 thirdparty/dr_libs
	mv $@.part $@

build/ysfx-build/libysfx.a: | build/ysfx
	$(CMAKE) -S build/ysfx -B build/ysfx-build -DCMAKE_BUILD_TYPE=Release -DYSFX_PLUGIN=OFF -DYSFX_TESTS=OFF -DYSFX_TOOLS=OFF -DYSFX_GFX=OFF
	$(CMAKE) --build build/ysfx-build --parallel $(JOBS)

build/parity/render_jsfx: tests/render_jsfx.cpp build/ysfx-build/libysfx.a
	@mkdir -p build/parity
	$(CXX) -std=c++17 -O2 -I build/ysfx/include $< $$(find build/ysfx-build/ -name '*.a') $(SYSTEM_LIBS) -o $@

# The original with a sequencer that keeps the tempo and starts without a ghost note: see scripts/tap_jsfx.py
build/parity/exact.jsfx: scripts/tap_jsfx.py | $(DSPPORTS)
	@mkdir -p build/parity
	$(PYTHON) scripts/tap_jsfx.py "$(JSFX)" $@

build/parity/compare_acid: tests/compare_acid.cpp plugin/AcidHost.h plugin/Patterns.h generated/acid_dsp.h
	@mkdir -p build/parity
	$(CXX) -std=c++20 -O3 $< -o $@

# Twelve seconds of music: notes, slides and accents, the controllers, then patterns that a key starts
build/parity/music.f64: tests/web_parity.mjs build/parity/render_jsfx build/parity/exact.jsfx
	$(NODE) tests/web_parity.mjs events > build/parity/events.txt
	$(NODE) tests/web_parity.mjs moves > build/parity/moves.txt
	build/parity/render_jsfx build/parity/exact.jsfx $@ $$(cat build/parity/events.txt)

parity: parity-programs parity-page parity-plugin

parity-programs: build/parity/render_jsfx build/parity/exact.jsfx
	FAUSTPROBE="$(FAUSTPROBE)" $(PYTHON) tests/parity.py build/parity/render_jsfx "$(JSFX)" build/parity/exact.jsfx

parity-page: build/parity/music.f64
	$(NODE) tests/web_parity.mjs compare build/parity/music.f64 -80

parity-plugin: build/parity/music.f64 build/parity/compare_acid
	xargs build/parity/compare_acid build/parity/music.f64 -80 < build/parity/moves.txt
