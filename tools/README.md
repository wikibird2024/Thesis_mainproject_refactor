# Tools & Build Scripts

Utility scripts for development and CI/CD automation.

## env.sh

**Purpose:** Source ESP-IDF environment and set Python version

**Usage:**
```bash
source tools/env.sh
```

**What it does:**
- Sets `PYENV_VERSION=system` (use system Python, not pyenv)
- Sources ESP-IDF export script from `~/esp/esp-idf/`

**Setup:**
If your ESP-IDF is installed elsewhere, edit the path:
```bash
# Instead of ~/esp/esp-idf, use your actual path:
export IDF_PATH=/opt/esp-idf-v5.0
source $IDF_PATH/export.sh
```

## Quick Build

After sourcing environment:
```bash
cd mainproject_refactor
source tools/env.sh
idf.py set-target esp32
idf.py menuconfig
idf.py build
idf.py flash -p /dev/ttyUSB0
idf.py monitor -p /dev/ttyUSB0
```

## Future Scripts

This directory is intended for:
- `flash.sh` — Automated flashing with error checking
- `test.sh` — Unit test runner
- `deploy.sh` — Production deployment automation
- `collect_metrics.sh` — Post-build size/memory analysis
