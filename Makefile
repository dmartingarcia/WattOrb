IMAGE := hadashboard-test
RUN := docker run --rm --network none --user $(shell id -u):$(shell id -g) -v "$(CURDIR)":/work -w /work $(IMAGE)
PIO ?= pio

.DEFAULT_GOAL := help
.PHONY: help deps image test lint screenshots check build flash ota monitor example hooks

help: ## Show this help
	@grep -E '^[a-z]+:.*## ' $(MAKEFILE_LIST) | awk -F':.*## ' '{printf "  %-12s %s\n", $$1, $$2}'

deps:
	@tools/deps.sh

image:
	@docker build -q -t $(IMAGE) - < tests/Dockerfile >/dev/null

test: deps image ## Host tests of the real firmware sources (Docker, no network)
	$(RUN) tests/run.sh

lint: image ## Static analysis
	$(RUN) cppcheck --enable=warning,performance,portability --error-exitcode=1 --inline-suppr --quiet \
	  --suppress=missingIncludeSystem --suppress=missingInclude -I src src

screenshots: test ## Regenerate docs/img with the real drawing code
	python3 tools/ppm2png.py build/sim docs/img

check: lint test ## Everything the pre-commit hook runs

build: ## Compile the firmware
	$(PIO) run -e hadashboard

flash: ## Flash over USB: make flash PORT=/dev/cu.usbmodemXXXX
	$(PIO) run -e hadashboard -t upload $(if $(PORT),--upload-port $(PORT))

ota: ## Flash over WiFi: OTA_PASS=<password> make ota HOST=<ip>
	$(PIO) run -e hadashboard_ota -t upload $(if $(HOST),--upload-port $(HOST))

monitor: ## Serial monitor
	$(PIO) device monitor -e hadashboard

example: ## Flash the minimal hello-screen sketch
	$(PIO) run -e hello -t upload $(if $(PORT),--upload-port $(PORT))

hooks: ## Enable the pre-commit hook
	git config core.hooksPath .githooks
