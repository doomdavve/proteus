#!/usr/bin/env python3
"""Export the SVG icon to the master PNG and desktop icon containers.

Requires Pillow, Playwright and its Chromium browser (or --executable for Chrome).
Run from any directory; the SVG is the sole artwork source.
"""

import argparse
from io import BytesIO
from pathlib import Path

from PIL import Image
from playwright.sync_api import sync_playwright


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", help="Use an installed Chromium/Chrome executable")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    desktop = root / "assets/icons"
    desktop.mkdir(exist_ok=True)
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch(executable_path=args.executable)
        page = browser.new_page(viewport={"width": 1024, "height": 1024},
                                device_scale_factor=1)
        svg = (desktop / "wake-velocity.svg").read_text()
        page.set_content('<style>html,body{margin:0}svg{display:block;width:1024px;'
                         'height:1024px}</style>' + svg)
        master = Image.open(BytesIO(page.locator("svg").screenshot())).convert("RGB")
        browser.close()
    master.save(desktop / "wake-velocity.png")
    master.save(desktop / "wake-velocity.ico", sizes=[(n, n) for n in (16, 24, 32, 48, 64, 128, 256)])
    master.save(desktop / "wake-velocity.icns")
    print("Updated assets/icons/wake-velocity.{png,ico,icns}")


if __name__ == "__main__":
    main()
