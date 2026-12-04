# NCAA 2014-nx: is the emulator run still on the title screen? In Ryujinx the title now and then ignores the scripted
# START (the cause is not known; the console runs did not show it), which voids the run. This reads the captures whose
# app time lies in [from, to] seconds and exits 1 when any of them shows the title's red "PRESS START" button.
#   python tools/ncaa_title_check.py <captures folder> <from> <to>
import glob
import os
import re
import sys

from PIL import Image

folder, first, last = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
for path in sorted(glob.glob(os.path.join(folder, "captura_*.png"))):
    found = re.search(r"captura_\d+_(\d+)s", os.path.basename(path))
    if not found or not first <= int(found.group(1)) <= last:
        continue
    try:
        image = Image.open(path).convert("RGB").resize((320, 180))
    except OSError:
        continue  # still being written
    # the button's red ground, and the white page to its left and right
    button = list(image.crop((108, 138, 156, 148)).get_flattened_data())
    red = sum(1 for r, g, b in button if r > 110 and g < 90 and b < 90) / len(button)
    page = list(image.crop((60, 138, 90, 148)).get_flattened_data()) + list(image.crop((205, 138, 225, 148)).get_flattened_data())
    white = sum(1 for r, g, b in page if r > 190 and g > 190 and b > 190) / len(page)
    if red > 0.4 and white > 0.6:
        print("title screen in", os.path.basename(path))
        sys.exit(1)
sys.exit(0)
