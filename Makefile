QMK_REV := 57e682caa0a821e6de1b589e6f983f266151ab02
CHIBIOS_REV := 41e112ce20d85dd8be9362777fbf107586d1cbd2
CONTRIB_REV := 58047eb6b31eedc320b20720fea4b8273a7dd71e
PRINTF_REV := c2e3b4e10d281e7f0f694d3ecbd9f320977288cc
LUFA_REV := 549b97320d515bfca2f95c145a67bd13be968faa
PINS := $(QMK_REV) $(CHIBIOS_REV) $(CONTRIB_REV) $(PRINTF_REV) $(LUFA_REV)

QMK := .upstream/qmk
KEYMAP := keyboards/keychron/v1/ansi_encoder/keymaps/prism
VIA := v1_ansi_encoder_prism.json
BIN := keychron_v1_ansi_encoder_prism.bin

.PHONY: all prepare help
all: prepare
	@mkdir -p $(QMK)/$(KEYMAP)
	@set -e; for file in $(QMK)/$(KEYMAP)/*; do \
		test -f source/$(KEYMAP)/"$${file##*/}" || rm -f "$$file"; \
	done; \
	for file in source/$(KEYMAP)/* source/quantum/rgb_matrix/rgb_matrix.c; do \
		dest=$(QMK)/$${file#source/}; \
		cmp -s "$$file" "$$dest" || cp "$$file" "$$dest"; \
	done
	QMK_HOME="$(CURDIR)/$(QMK)" GIT_CEILING_DIRECTORIES="$(CURDIR)/.upstream" \
		$(MAKE) -C $(QMK) -j2 SKIP_GIT=yes QMK_USERSPACE= keychron/v1/ansi_encoder:prism
	mkdir -p dist
	cp $(QMK)/$(BIN) source/$(KEYMAP)/$(VIA) dist/

# Publish the workspace only after all five archives have extracted successfully.
prepare:
	@set -eu; \
	if test -L .upstream || test -L dist; then echo 'Build directories must not be symlinks.' >&2; exit 1; fi; \
	if test -e $(QMK); then \
		if test -L $(QMK) || test -e $(QMK)/.git || ! printf '%s\n' '$(PINS)' | cmp -s - $(QMK)/.pins; then \
			echo 'Unexpected QMK cache. Move .upstream aside and rerun make.' >&2; exit 1; \
		fi; \
		exit 0; \
	fi; \
	mkdir -p .upstream; \
	stage=$$(mktemp -d .upstream/fetch.XXXXXXXX); \
	trap 'rm -rf "$$stage"' EXIT; \
	fetch() { \
		echo "Fetching $$1 at $$2"; \
		curl -fsSL --max-time 300 "https://codeload.github.com/$$1/tar.gz/$$2" -o "$$stage/archive.tar.gz"; \
		mkdir -p "$$stage/qmk/$$3"; \
		tar -xzf "$$stage/archive.tar.gz" --strip-components=1 -C "$$stage/qmk/$$3"; \
	}; \
	fetch Keychron/qmk_firmware $(QMK_REV) .; \
	fetch Keychron/ChibiOS $(CHIBIOS_REV) lib/chibios; \
	fetch Keychron/ChibiOS-Contrib $(CONTRIB_REV) lib/chibios-contrib; \
	fetch qmk/printf $(PRINTF_REV) lib/printf; \
	fetch qmk/lufa $(LUFA_REV) lib/lufa; \
	printf '%s\n' '$(PINS)' > "$$stage/qmk/.pins"; \
	mv "$$stage/qmk" $(QMK)

help:
	@echo 'make          Build firmware and VIA JSON in dist/ without flashing.'
	@echo 'make prepare  Cache pinned QMK sources and libraries under .upstream/.'
	@echo 'Requires curl, tar, git, QMK CLI, ARM GCC and dfu-suffix on PATH.'
