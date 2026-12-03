# Stringler - guitar MIDI: turns MIDI notes into expressive guitar MIDI
# (legato glides, vibrato, chord shifting, scale filtering, CC dynamics).
# Functional recreation of the core tracking/expression pipeline of a
# commercial guitar-MIDI plugin (see README, "Research" section).
#
# Built with DPF: one codebase -> LV2 (+ modgui), VST3, CLAP and a JACK
# standalone app. The audio path is a transparent passthrough; the
# instrument logic is the MIDI engine in plugins/Stringler/PluginStringler.cpp.
#
# Targets:
#   make               build all formats into bin/
#   make NOUI=true     DSP only (build hosts without cairo/X11)
#   make FORMATS=vst3  only the listed formats, colon-separated (used by the
#                      CI releases: FORMATS=lv2_sep:vst3:clap / vst3 / au)
#   make install       install the LV2 bundle into $(INSTALL_DIR)
#   make install-all   also VST3 and CLAP into $(VST3_DIR) / $(CLAP_DIR)
#   make test          LV2 C-API test harness (MIDI engine behaviour)
#   make test-ui       drive the real UI under Xvfb (needs xvfb-run, XTest)
#   make test-modgui   check the modgui in headless Chrome (needs PIL)
#   make test-clap     CLAP load/process smoke test
#   make test-all      all of the above
#   make brand         regenerate plugins/Stringler/BrandPath.hpp (needs fontTools)
#   make presets       regenerate plugins/Stringler/Presets.hpp from presets/*.json
#   make screenshot    re-render screenshot.png (README image) from the artwork
#   make modgui        re-render the modgui images from the artwork
#   make clean
#
# The audio path is a transparent stereo passthrough; the MIDI engine
# lives in the DPF wrapper. The lv2_sep target keeps the DSP binary free
# of X11/cairo so mod-host can load it.

PLUG    := stringler
BUNDLE  := bin/$(PLUG).lv2

PREFIX      ?= /usr
INSTALL_DIR ?= $(PREFIX)/lib/lv2
VST3_DIR    ?= $(PREFIX)/lib/vst3
CLAP_DIR    ?= $(PREFIX)/lib/clap
BIN_DIR     ?= $(PREFIX)/bin

# Formats built into bin/ (passed to the plugin makefile). The default
# builds everything locally; the release workflow overrides it per
# platform with a colon-separated list, so the value needs no shell
# quoting: FORMATS=lv2_sep:vst3:clap (Linux), FORMATS=vst3 (Windows),
# FORMATS=au (macOS).
TARGETS ?= lv2_sep vst3 clap jack
ifneq ($(FORMATS),)
TARGETS := $(subst :, ,$(FORMATS))
endif
WITH_LV2 := $(if $(filter lv2 lv2_sep,$(TARGETS)),true,false)

TTL_GEN := dpf/utils/lv2_ttl_generator

.PHONY: screenshot all plugin ttl brand presets modgui install install-all test test-clap test-ui test-modgui test-all clean distclean

all: ttl

# queried by the CI action before building
features:
	@echo "features: LV2 (DSP+UI+modgui), VST3, CLAP, JACK standalone"

dpf/Makefile.plugins.mk:
	git submodule update --init --recursive

$(TTL_GEN): dpf/Makefile.plugins.mk
	$(MAKE) -C dpf/utils/lv2-ttl-generator

plugin: dpf/Makefile.plugins.mk
	$(MAKE) -C plugins/Stringler NOUI=$(NOUI) TARGETS="$(TARGETS)"

ifeq ($(WITH_LV2),true)
# generate the LV2 TTL (incl. presets.ttl from the plugin programs) and
# add the static modgui
ttl: plugin $(TTL_GEN) modgui
	EXE_WRAPPER="$(EXE_WRAPPER)" dpf/utils/generate-ttl.sh bin
	# DPF prefixes audio port symbols with "lv2_"; restore the plugin's
	# original "in"/"out" (pedalboards store connections by symbol)
	# -i.bak works with both GNU sed (Linux) and BSD sed (macOS)
	sed -i.bak -e 's/lv2:symbol "lv2_in"/lv2:symbol "in"/' \
	           -e 's/lv2:symbol "lv2_out"/lv2:symbol "out"/' \
	           -e 's/lv2:symbol "lv2_in_r"/lv2:symbol "in_r"/' \
	           -e 's/lv2:symbol "lv2_out_r"/lv2:symbol "out_r"/' $(BUNDLE)/$(PLUG)_dsp.ttl
	rm -f $(BUNDLE)/$(PLUG)_dsp.ttl.bak
	rm -rf $(BUNDLE)/modgui
	cp -r modgui $(BUNDLE)/modgui
	mv $(BUNDLE)/modgui/modgui.ttl $(BUNDLE)/modgui.ttl
else
ttl: plugin
	@echo "TARGETS=$(TARGETS): no LV2 bundle, skipping the TTL/modgui step"
endif

brand:
	python3 tools/gen_brand.py --font Bitcount --text dataforte --ns sl_brand --out BrandPath.hpp

presets:
	python3 tools/gen_presets.py presets/stringler.json plugins/Stringler/Presets.hpp

build/render_modgui: tools/render_modgui.cpp plugins/Stringler/Artwork.hpp
	mkdir -p build
	$(CXX) -O2 -std=c++17 -Wall -o $@ $< $$(pkg-config --cflags --libs cairo)

modgui: build/render_modgui
	mkdir -p modgui
	build/render_modgui modgui

# README image: the face at its default settings, 1.5x the design size
screenshot: build/render_modgui
	build/render_modgui --preview screenshot.png 1.5

install: ttl
	mkdir -p "$(DESTDIR)$(INSTALL_DIR)"
	rm -rf "$(DESTDIR)$(INSTALL_DIR)/$(PLUG).lv2"
	cp -r $(BUNDLE) "$(DESTDIR)$(INSTALL_DIR)/"

install-all: install
	mkdir -p "$(DESTDIR)$(VST3_DIR)" "$(DESTDIR)$(CLAP_DIR)" "$(DESTDIR)$(BIN_DIR)"
	rm -rf "$(DESTDIR)$(VST3_DIR)/$(PLUG).vst3"
	cp -r bin/$(PLUG).vst3 "$(DESTDIR)$(VST3_DIR)/"
	cp bin/$(PLUG).clap "$(DESTDIR)$(CLAP_DIR)/"
	cp bin/$(PLUG) "$(DESTDIR)$(BIN_DIR)/$(PLUG)"

test: ttl
	$(CC) -O2 -Idpf/distrho/src -o build/sl_test tests/sl_test.c -ldl -lm
	build/sl_test $(CURDIR)/$(BUNDLE)/$(PLUG)_dsp.so

# Drives the real UI under Xvfb with XTest: host->UI values, knob drags,
# wheel, double-click reset, segmented toggles, the split spinner, the
# footswitch, resizes and screenshots (including the live note display fed
# through the output control ports).
# LV2 control ports (0-based): mono in 0, mono out 1, events in 2, events out 3;
# user parameters: mode 4, bend 5, steal 6, gate 7, legato 8, legatoms 9,
# vibdepth 10, vibrate 11, chordshift 12, chordwheel 13, transpose 14,
# scale 15, root 16, octdown 17, split 18, lowschan 19, highschan 20,
# brightamt 21, brightcc 22, loudamt 23, loudcc 24, velnorm 25, outchan 26,
# source 27, tracklow 28, trackres 29, trackbright 30, trackjitter 31,
# bendtrig 32, bypass 33;
# live outputs: level 34, gate 35, note 36, cents 37, voices 38,
# note0..3 39/41/43/45, vel0..3 40/42/44/46.
UI_SHOTS ?= build/ui-shots
test-ui: ttl
	mkdir -p build $(UI_SHOTS)
	$(CC) -O2 -o build/ui_test tests/ui_test.c -ldl -lm -lX11 -lXtst
	xvfb-run -a -s "-screen 0 1400x1400x24" build/ui_test \
	  $(CURDIR)/$(BUNDLE)/$(PLUG)_ui.so http://dataforte.net/plugins/$(PLUG) \
	  $(CURDIR)/$(BUNDLE)/ 480x840 portmap:lv2_enabled=33 \
	  size:480x840 shot:$(UI_SHOTS)/default.png \
	  set:4=1 set:5=48 set:33=0 shot:$(UI_SHOTS)/host-values.png \
	  hover:382.5,200.0 shot:$(UI_SHOTS)/tooltip.png \
	  drag:55,378.75,-60 expect:5\>12 \
	  wheel:415,378.75,3 expect:11\>5 \
	  drag:175,378.75,60 expect:9\<30 dclick:175,378.75 expect:9=30 \
	  click:347.5,112.5 expect:4=0 \
	  wheel:382.5,112.5,1 expect:4=1 \
	  wheel:382.5,112.5,-1 expect:4=0 \
	  set:15=0 click:92.5,580 expect:15=1 \
	  set:18=0 click:105,656.25 expect:18=40 \
	  click:168,649 expect:18=41 \
	  click:168,663 expect:18=40 \
	  click:335,146.25 expect:27=0 \
	  click:382.5,146.25 expect:27=1 \
	  click:429,146.25 expect:27=2 \
	  drag:55,268.75,-30 expect:28\>40 \
	  click:240,800 expect:33=1 \
	  click:240,800 expect:33=0 \
	  set:34=96 set:35=1 set:36=59 set:37=-7 set:38=4 \
	  set:39=40 set:40=88 set:41=47 set:42=74 set:43=52 set:44=66 set:45=59 set:46=115 \
	  hover:240,65 \
	  set:4=1 set:27=2 shot:$(UI_SHOTS)/telemetry-poly.png \
	  set:39=59 set:40=96 set:4=0 shot:$(UI_SHOTS)/telemetry-mono.png \
	  resize:690x950 size:690x950 shot:$(UI_SHOTS)/690x950.png \
	  resize:500x373 shot:$(UI_SHOTS)/500x373-letterbox.png \
	  program:0,1 shot:$(UI_SHOTS)/preset.png

# CLAP: load through the factory, activate, process, list parameters
test-clap: ttl
	mkdir -p build
	$(CC) -O2 -std=c11 -Idpf/distrho/src -o build/clap_check tests/clap_check.c -ldl -lm
	build/clap_check bin/$(PLUG).clap net.dataforte.$(PLUG) 43

test-all: test test-clap test-ui test-modgui

# Renders the modgui in headless Chrome at the given values and checks
# every control against the cairo artwork (needs google-chrome + PIL).
# Every film strip must be placed at the same frame as the cairo render,
# so all 24 parameter values are passed (plus the LED state, which
# follows bypass).
test-modgui: build/render_modgui modgui ttl
	python3 tests/modgui_ports_check.py $(BUNDLE)/$(PLUG)_dsp.ttl modgui/icon.html
	build/render_modgui --preview build/modgui-ref.png 1.6 \
	  0 12 1 0.1 1 30 0 5 0 0 0 0 0 1 50 1 1 0 1 0 7 0 1 2 40 0 2 0 50 > /dev/null
	python3 tests/modgui_check.py modgui build build/modgui-ref.png \
	  mode=0:0:1 bend=12:0:48 steal=1:0:12 gate=0.1:0:1 \
	  legato=1:0:1 legatoms=30:0:100 vibdepth=0:0:200 vibrate=5:0:10 \
	  chordshift=0:-12:12 chordwheel=0:0:3 transpose=0:-24:24 \
	  scale=0:0:17 root=0:0:11 octdown=1:0:2 split=50:0:64 \
	  lowschan=1:1:16 highschan=1:1:16 brightamt=0:0:2 brightcc=1:0:127 \
	  loudamt=0:0:2 loudcc=7:0:127 velnorm=0:0:127 outchan=1:1:16 \
	  source=2:0:2 tracklow=40:33:60 trackres=0:0:3 \
	  trackbright=2:0:4 trackjitter=0:0:3 bendtrig=50:0:100 bypass=0:0:1 led=on

clean:
	$(MAKE) -C plugins/Stringler clean
	rm -rf bin build

distclean: clean
	$(MAKE) -C dpf clean

# --- website fragment -------------------------------------------------------
# site/ holds the page data (plugin.json, body.md) plus a hero render and one
# image per preset, generated from the artwork. `make site-check` compares a
# digest of the inputs with site/.render-stamp, so a fragment that no longer
# matches its artwork fails CI without needing a renderer.
site: build/render_modgui
	python3 tools/gen_site.py

site-check:
	python3 tools/gen_site.py --check

.PHONY: site site-check
