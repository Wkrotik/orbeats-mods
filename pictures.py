#!/usr/bin/env python3
"""Draws the pictures of OrBeats' own mods. Needs rsvg-convert and an OrBeats checkout next to this folder. Any 512 x 512 PNG does for other mods."""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parent / "Orbeats/app/assets"))
from mod_pictures import BLUE, DIM, INK, LINE, RED, draw

draw(''.join(f'<path d="M{136+60*i} {256-h}v{2*h}" {LINE} stroke="{BLUE if i % 2 else RED}"/>' for i,h in enumerate([42,94,146,94,42])), ROOT / 'pictures/hitsound-tweaqs.png')
draw(f'<path d="M126 186h260M126 326h260" {LINE} stroke="{INK}"/><circle cx="204" cy="186" r="38" fill="{RED}"/><circle cx="314" cy="326" r="38" fill="{BLUE}"/>', ROOT / 'pictures/practice-tweaqs.png')
draw(f'<circle cx="256" cy="256" r="99" fill="{RED}"/><path d="M194 256a62 62 0 0 1 62-62" {LINE} stroke="{INK}"/>' +
     ''.join(f'<path d="M256 96v28" transform="rotate({i*45} 256 256)" {LINE} stroke="{BLUE}"/>' for i in range(8)), ROOT / 'pictures/bomb-qolorer.png')

draw(f'<path d="M134 340a130 130 0 1 1 244 0" {LINE} stroke="{INK}"/><path d="M256 306l62-92" {LINE} stroke="{BLUE}"/><circle cx="256" cy="312" r="26" fill="{BLUE}"/>', ROOT / "pictures/performance.png")
draw(f'<rect x="150" y="196" width="120" height="120" rx="22" fill="{RED}" transform="rotate(-10 210 256)"/><path d="M322 176l34-26M338 256h48M322 336l34 26" {LINE} stroke="{DIM}"/>'
     f'<path d="M136 376L376 136" {LINE} stroke="{INK}"/>', ROOT / "pictures/tweaks.png")
draw(f'<path d="M256 118v176M186 230l70 70 70-70" {LINE} stroke="{BLUE}"/><path d="M130 296v66a28 28 0 0 0 28 28h196a28 28 0 0 0 28-28v-66" {LINE} stroke="{INK}"/>', ROOT / "pictures/song-downloader.png")
draw(f'<path d="M126 256h230M306 200l56 56-56 56" {LINE} stroke="{INK}"/><path d="M400 160v192" {LINE} stroke="{BLUE}"/><rect x="112" y="150" width="60" height="60" rx="12" fill="{RED}"/>', ROOT / "pictures/jump-distance.png")

SHAPES = {
    "beat-together": f'<circle cx="176" cy="196" r="42" fill="{RED}"/><circle cx="336" cy="196" r="42" fill="{BLUE}"/><path d="M118 350a58 58 0 0 1 116 0M278 350a58 58 0 0 1 116 0" {LINE} stroke="{INK}"/><path d="M226 130h60" {LINE} stroke="{DIM}"/>',
    "steady-frame-rate": f'<path d="M116 256h70l36-92 60 184 36-92h78" {LINE} stroke="{BLUE}"/><path d="M116 392h280" {LINE} stroke="{INK}"/><path d="M116 120h280" {LINE} stroke="{DIM}"/>',
    "play-without-vr": f'<rect x="112" y="126" width="288" height="200" rx="28" {LINE} stroke="{INK}"/><path d="M200 394h112" {LINE} stroke="{DIM}"/><path d="M184 276l44-92" {LINE} stroke="{RED}"/><path d="M328 276l-44-92" {LINE} stroke="{BLUE}"/>',
    "cover-expander": f'<rect x="126" y="126" width="260" height="260" rx="34" {LINE} stroke="{INK}"/><path d="M206 306L306 206M250 196h66v66M262 316h-66v-66" {LINE} stroke="{BLUE}"/>',
    "custom-sounds": f'<path d="M136 216h54l72-62v204l-72-62h-54z" fill="{INK}"/><path d="M308 206a70 70 0 0 1 0 100" {LINE} stroke="{BLUE}"/><path d="M346 166a126 126 0 0 1 0 180" {LINE} stroke="{RED}"/>',
    "slice-details": f'<rect x="146" y="146" width="220" height="220" rx="48" {LINE} stroke="{RED}"/><path d="M206 196h100l-50 50z" fill="{INK}"/><path d="M290 112L262 400" {LINE} stroke="{BLUE}"/>',
    "song-chart-visualizer": f'<path d="M128 128v256h256" {LINE} stroke="{INK}"/><path d="M176 326l52-70 48 34 62-120 40 50" {LINE} stroke="{BLUE}"/><circle cx="276" cy="290" r="26" fill="{RED}"/>',
    "anti-vertigo": f'<path d="M116 300l70-60h140l70 60z" fill="{BLUE}"/><path d="M116 300v24h280v-24" {LINE} stroke="{BLUE}"/><circle cx="256" cy="136" r="24" fill="{INK}"/><path d="M256 172v56" {LINE} stroke="{INK}"/><path d="M196 388h120" {LINE} stroke="{DIM}"/>',
    "clock": f'<circle cx="256" cy="256" r="124" {LINE} stroke="{INK}"/><path d="M256 182v74l50 34" {LINE} stroke="{BLUE}"/>',
    "quick-restart": f'<path d="M352 176a120 120 0 1 0 24 100" {LINE} stroke="{INK}"/><path d="M366 122v66h-66" {LINE} stroke="{INK}"/><path d="M232 214v84M280 214v84" {LINE} stroke="{BLUE}"/>',
    "nightcore": f'<path d="M206 340V166l140-26v170" {LINE} stroke="{INK}"/><circle cx="176" cy="340" r="32" fill="{RED}"/><circle cx="316" cy="310" r="32" fill="{BLUE}"/>',
    "hide-packs": f'<path d="M116 256c70-104 210-104 280 0-70 104-210 104-280 0z" {LINE} stroke="{INK}"/><circle cx="256" cy="256" r="34" fill="{BLUE}"/><path d="M150 372l212-232" {LINE} stroke="{RED}"/>',
    "unicode": f'<path d="M206 112v46M110 172h192M262 172C246 262 190 324 112 356M150 172c20 70 62 122 118 158" {LINE} stroke="{INK}"/><circle cx="350" cy="342" r="66" {LINE} stroke="{BLUE}"/><path d="M322 354q28 26 56 0" {LINE} stroke="{BLUE}" style="stroke-width:16"/><circle cx="328" cy="324" r="9" fill="{BLUE}"/><circle cx="372" cy="324" r="9" fill="{BLUE}"/>',
    "score-percentage": f'<path d="M352 150L160 362" {LINE} stroke="{INK}"/><circle cx="186" cy="186" r="38" {LINE} stroke="{BLUE}"/><circle cx="326" cy="326" r="38" {LINE} stroke="{RED}"/>',
    "playlist-manager": f'<path d="M136 176h170M136 256h170M136 336h90" {LINE} stroke="{INK}"/><path d="M330 280v112M274 336h112" {LINE} stroke="{BLUE}"/>',
    "better-song-list": f'<path d="M136 170h150M136 256h110M136 342h70" {LINE} stroke="{INK}"/><path d="M340 160v184M296 304l44 44 44-44" {LINE} stroke="{BLUE}"/>',
    "smoothed-controller": f'<path d="M120 300c30-90 50 60 80-30s40 40 70-20" {LINE} stroke="{DIM}"/><path d="M120 340C200 340 250 190 388 180" {LINE} stroke="{BLUE}"/><circle cx="388" cy="180" r="26" fill="{INK}"/>',
    "hit-score-visualizer": f'<path d="M150 190l34-28v188M236 190l34-28v188" {LINE} stroke="{INK}"/><path d="M386 162h-62v76c50-22 70 10 70 48 0 44-30 64-74 60" {LINE} stroke="{INK}"/><path d="M140 396h250" {LINE} stroke="{BLUE}"/>',
    "recently-played": f'<path d="M160 196a114 114 0 1 1-16 84" {LINE} stroke="{INK}"/><path d="M148 130v70h70" {LINE} stroke="{INK}"/><path d="M256 190v70l48 32" {LINE} stroke="{BLUE}"/>',
    "custom-models": f'<path d="M150 372l180-222" {LINE} stroke="{RED}"/><path d="M362 372L182 150" {LINE} stroke="{BLUE}"/><path d="M150 372l24-30M362 372l-24-30" stroke-width="44" fill="none" stroke-linecap="round" stroke="{INK}"/>',
    "mod-settings": f'<path d="M136 180h240M136 256h240M136 332h240" {LINE} stroke="{INK}"/><circle cx="302" cy="180" r="30" fill="{BLUE}"/><circle cx="196" cy="256" r="30" fill="{BLUE}"/><circle cx="272" cy="332" r="30" fill="{BLUE}"/>',
    "songcore": f'<rect x="132" y="146" width="248" height="52" rx="26" fill="{RED}"/><rect x="132" y="230" width="248" height="52" rx="26" fill="{BLUE}"/><path d="M158 340h150" {LINE} stroke="{INK}"/>',
    "trick-saber": f'<path d="M146 262a111 111 0 0 1 194-80l22 30m0-63v63h-63M366 250a111 111 0 0 1-194 80l-22-30m0 63v-63h63" {LINE} stroke="{INK}"/><path d="M324 124L213 338" {LINE} stroke="{BLUE}"/><path d="M213 338l-23 44" {LINE} stroke="{RED}"/>',
    "saber-offset": f'<path d="M168 372L330 150" {LINE} stroke="{BLUE}"/><path d="M168 372l30-41" stroke-width="44" fill="none" stroke-linecap="round" stroke="{INK}"/><path d="M300 330h96M348 282v96" {LINE} stroke="{INK}"/>',
    "intro-skip": f'<path d="M140 176l84 80-84 80zM246 176l84 80-84 80z" fill="{INK}"/><path d="M372 170v172" {LINE} stroke="{BLUE}"/>',
    "counters": f'<rect x="126" y="150" width="260" height="212" rx="26" {LINE} stroke="{INK}"/><path d="M180 312v-40M232 312v-76M284 312v-54M336 312v-108" {LINE} stroke="{BLUE}"/>',
    "noodle-extensions": f'<path d="M128 330c50-150 90 60 140-60s70-110 116-40" {LINE} stroke="{BLUE}"/><rect x="146" y="150" width="88" height="88" rx="18" fill="{RED}" transform="rotate(-22 190 194)"/>',
    "mapping-extensions": f'<path d="M132 132v248h248" {LINE} stroke="{INK}"/><path d="M206 206h26M290 206h26M206 290h26" {LINE} stroke="{DIM}"/><rect x="290" y="290" width="76" height="76" rx="16" fill="{RED}"/>'
                          f'<rect x="352" y="118" width="60" height="60" rx="13" fill="{BLUE}"/>',
    "chroma": f'<circle cx="216" cy="222" r="78" fill="{RED}"/><circle cx="302" cy="222" r="78" fill="{BLUE}" fill-opacity=".85"/><circle cx="259" cy="298" r="78" fill="{INK}" fill-opacity=".8"/>',
    "developer-tools": f'<path d="M206 176l-84 80 84 80M306 176l84 80-84 80" {LINE} stroke="{INK}"/><path d="M286 142l-60 228" {LINE} stroke="{RED}"/>',
}
for name, shape in SHAPES.items():
    draw(shape, ROOT / f"pictures/{name}.png")
