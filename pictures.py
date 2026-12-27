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
