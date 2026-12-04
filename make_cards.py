'''
Converts the kerenel_Cards sprite files to CARD00.RAW ... CARD52.RAW
(56 x 80 pixels, RGB565, 8960 bytes each)
'''
# Command: python3 make_cards.py --cards unzipped_folder --out cards_folder --back blue
# Needs pip install pillow
# For help with commands: python make_cards.py --help

import argparse
import os
import struct
from PIL import Image

W = 56
H = 80

# Game card number = suit * 13 + rank (ace is 0, king is 12).
# Each entry is the file number of that suit's ace. The next 12 files are 2 through king.
ACE_IMAGE = {
    0: 43,   # clubs (black)
    1: 29,   # diamonds (red)
    2: 1,    # hearts
    3: 15,   # spades
}
BACK_IMAGE = {"red": 28, "blue": 42}

TABLE_RGB = (0, 128, 32)

def card_path(folder, number):
    return os.path.join(folder, "%02d_kerenel_Cards.png" % number)

def to_bytes(path):
    img = Image.open(path).convert("RGBA")
    background = Image.new("RGBA", img.size, TABLE_RGB + (255,))
    img = Image.alpha_composite(background, img).convert("RGB")

    if (img.size != (W, H)):
        img = img.resize((W, H), Image.NEAREST)

    # R, G, B for every pixel
    raw = img.tobytes()   
    data = bytearray()
    for i in range(0, len(raw), 3):
        r, g, b = raw[i], raw[i + 1], raw[i + 2]
        # 5 bits red, 6 bits green, 5 bits blue
        value = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        # Low byte first
        data += struct.pack("<H", value)   
    return bytes(data)

parser = argparse.ArgumentParser()
parser.add_argument("--cards", required=True, help="Folder with the card PNGs")
parser.add_argument("--out", default="cards_folder", help="Folder for the .RAW files. Name should be 8 characters or fewer.")
parser.add_argument("--back", default="red", choices=["red", "blue"], help="Card back colour")
args = parser.parse_args()

os.makedirs(args.out, exist_ok=True)
missing = []

for suit in range(4):
    for rank in range(13):
        number = suit * 13 + rank
        path = card_path(args.cards, ACE_IMAGE[suit] + rank)
        if not os.path.exists(path):
            missing.append(path)
            continue
        open(os.path.join(args.out, "CARD%02d.RAW" % number), "wb").write(to_bytes(path))

path = card_path(args.cards, BACK_IMAGE[args.back])

if (os.path.exists(path)):
    open(os.path.join(args.out, "CARD52.RAW"), "wb").write(to_bytes(path))
else:
    missing.append(path)

if (missing):
    print("Missing:", *missing, sep="\n  ")
else:
    print("Done: 53 files written to", args.out)