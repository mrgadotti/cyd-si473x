# Thin wrapper around PlatformIO (GNU make, Linux and Windows). Recipes use nothing but pio, Chrome and `cd .`.
ENVS := $(patsubst [env:%],%,$(filter [env:%],$(file < platformio.ini)))
MANUALS := en pt-br de

ifeq ($(origin PIO),undefined)
ifneq ($(findstring PlatformIO,$(shell pio --version 2>&1)),)
PIO := pio
else ifeq ($(OS),Windows_NT)
PIO := "$(USERPROFILE)/.platformio/penv/Scripts/pio.exe"
else
PIO := "$(HOME)/.platformio/penv/bin/pio"
endif
endif

ifeq ($(OS),Windows_NT)
CHROME ?= C:/Program Files/Google/Chrome/Application/chrome.exe
else
CHROME ?= google-chrome
endif

# PORT and ENV count only from the command line: a variable of the same name in the shell must not pick a board
need = $(if $(filter command line,$(origin $(1))),$(if $($(1)),,$(error $(1) is empty)),$(error $(1) is missing on the command line, see make help))
need_env = $(call need,ENV)$(if $(filter $(ENV),$(ENVS)),,$(error unknown ENV "$(ENV)": use one of $(ENVS)))

define HELP
Targets:
  make help                      this text
  make all                       build every environment
  make <env>                     build one environment (same as: make build ENV=<env>)
  make upload ENV=<env> PORT=<port>
                                 build and upload; PORT is /dev/ttyUSB0, COM3, ...
  make erase ENV=<env> PORT=<port>
                                 ERASE THE WHOLE FLASH, deleting everything: firmware, settings, memories,
                                 touch calibration, Wi-Fi
  make clean                     delete the build output of every environment
  make doc                       rebuild the manual PDFs in docs/ (needs Google Chrome)
Environments: $(ENVS)
Variables: ENV, PORT, PIO (PlatformIO command), CHROME (Chrome or Chromium, for doc)
endef

.PHONY: help all build upload erase clean doc $(ENVS)

help:
	$(info $(HELP))
	@cd .

all:
	$(PIO) run $(addprefix -e ,$(ENVS))

$(ENVS):
	$(PIO) run -e $@

build:
	$(need_env)$(PIO) run -e $(ENV)

upload erase:
	$(need_env)$(call need,PORT)$(PIO) run -e $(ENV) -t $@ --upload-port $(PORT)

clean:
	$(PIO) run -t clean $(addprefix -e ,$(ENVS))

# Same command as docs/manual/build.sh
ifeq ($(OS),Windows_NT)
have_chrome = $(wildcard $(subst $() ,\ ,$(CHROME)))
else
have_chrome = $(findstring Chrom,$(shell "$(CHROME)" --version 2>&1))
endif

doc: $(addprefix doc-,$(MANUALS))

doc-%:
	$(if $(have_chrome),,$(error Chrome not found at "$(CHROME)": install Google Chrome or pass CHROME=<path>))"$(CHROME)" --headless=new --no-pdf-header-footer --print-to-pdf="$(CURDIR)/docs/manual-$*.pdf" "file://$(CURDIR)/docs/manual/$*.html"
