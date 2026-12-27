#!/usr/bin/env python3
"""Draws the pictures of OrBeats' own mods. Needs rsvg-convert and an OrBeats checkout next to this folder. Any 512 x 512 PNG does for other mods."""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parent / "Orbeats/app/assets"))
from mod_pictures import BLUE, DIM, INK, LINE, RED, draw

draw(f'<path d="M134 340a130 130 0 1 1 244 0" {LINE} stroke="{INK}"/><path d="M256 306l62-92" {LINE} stroke="{BLUE}"/><circle cx="256" cy="312" r="26" fill="{BLUE}"/>', ROOT / "pictures/performance.png")
draw(f'<rect x="150" y="196" width="120" height="120" rx="22" fill="{RED}" transform="rotate(-10 210 256)"/><path d="M322 176l34-26M338 256h48M322 336l34 26" {LINE} stroke="{DIM}"/>'
     f'<path d="M136 376L376 136" {LINE} stroke="{INK}"/>', ROOT / "pictures/tweaks.png")
draw(f'<path d="M126 256h230M306 200l56 56-56 56" {LINE} stroke="{INK}"/><path d="M400 160v192" {LINE} stroke="{BLUE}"/><rect x="112" y="150" width="60" height="60" rx="12" fill="{RED}"/>', ROOT / "pictures/jump-distance.png")

SHAPES = {
    "trick-saber": f'<path d="M146 262a111 111 0 0 1 194-80l22 30m0-63v63h-63M366 250a111 111 0 0 1-194 80l-22-30m0 63v-63h63" {LINE} stroke="{INK}"/><path d="M324 124L213 338" {LINE} stroke="{BLUE}"/><path d="M213 338l-23 44" {LINE} stroke="{RED}"/>',
    "saber-offset": f'<path d="M168 372L330 150" {LINE} stroke="{BLUE}"/><path d="M168 372l30-41" stroke-width="44" fill="none" stroke-linecap="round" stroke="{INK}"/><path d="M300 330h96M348 282v96" {LINE} stroke="{INK}"/>',
    "intro-skip": f'<path d="M140 176l84 80-84 80zM246 176l84 80-84 80z" fill="{INK}"/><path d="M372 170v172" {LINE} stroke="{BLUE}"/>',
    "bail-out": f'<circle cx="256" cy="256" r="118" {LINE} stroke="{INK}"/><circle cx="256" cy="256" r="48" {LINE} stroke="{RED}"/><path d="M173 173l49 49M290 290l49 49M339 173l-49 49M222 290l-49 49" {LINE} stroke="{INK}"/>',
    "counters": f'<rect x="126" y="150" width="260" height="212" rx="26" {LINE} stroke="{INK}"/><path d="M180 312v-40M232 312v-76M284 312v-54M336 312v-108" {LINE} stroke="{BLUE}"/>',
    "noodle-extensions": f'<path d="M128 330c50-150 90 60 140-60s70-110 116-40" {LINE} stroke="{BLUE}"/><rect x="146" y="150" width="88" height="88" rx="18" fill="{RED}" transform="rotate(-22 190 194)"/>',
    "mapping-extensions": f'<path d="M132 132v248h248" {LINE} stroke="{INK}"/><path d="M206 206h26M290 206h26M206 290h26" {LINE} stroke="{DIM}"/><rect x="290" y="290" width="76" height="76" rx="16" fill="{RED}"/>'
                          f'<rect x="352" y="118" width="60" height="60" rx="13" fill="{BLUE}"/>',
    "chroma": f'<circle cx="216" cy="222" r="78" fill="{RED}"/><circle cx="302" cy="222" r="78" fill="{BLUE}" fill-opacity=".85"/><circle cx="259" cy="298" r="78" fill="{INK}" fill-opacity=".8"/>',
    "developer-tools": f'<path d="M206 176l-84 80 84 80M306 176l84 80-84 80" {LINE} stroke="{INK}"/><path d="M286 142l-60 228" {LINE} stroke="{RED}"/>',
}
for name, shape in SHAPES.items():
    draw(shape, ROOT / f"pictures/{name}.png")
