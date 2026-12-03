#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
import runpy
from pathlib import Path
runpy.run_path(str(Path(__file__).with_name("package-public.py")),run_name="__main__")
